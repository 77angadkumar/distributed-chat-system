#include "chat/ChatServer.hpp"
#include "chat/ClientSession.hpp"
#include "chat/GroupService.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <string>
#include <thread>
#include <vector>

namespace {

std::filesystem::path temporary_user_file(const std::string& name) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path()
        / ("chat_server_groups_" + name + "_" + std::to_string(stamp) + ".json");
}

bool contains_text(const std::vector<std::string>& messages, const std::string& text) {
    return std::ranges::any_of(messages, [&](const std::string& message) {
        return message.find(text) != std::string::npos;
    });
}

}

TEST(GroupServiceTests, CreatesGroupWithOwnerAsMember) {
    chat::GroupService groups;

    std::string error;
    EXPECT_TRUE(groups.create_group("cpp_team", "alice", error));
    EXPECT_TRUE(groups.group_exists("cpp_team"));
    EXPECT_TRUE(groups.is_member("cpp_team", "alice"));
    EXPECT_EQ(groups.group_members("cpp_team", error), std::vector<std::string>{"alice"});
}

TEST(GroupServiceTests, DetectsDuplicateGroup) {
    chat::GroupService groups;

    std::string error;
    ASSERT_TRUE(groups.create_group("cpp_team", "alice", error));
    EXPECT_FALSE(groups.create_group("cpp_team", "bob", error));
    EXPECT_EQ(error, "[ERROR] Group already exists");
}

TEST(GroupServiceTests, JoinsAndPreventsDuplicateJoins) {
    chat::GroupService groups;

    std::string error;
    ASSERT_TRUE(groups.create_group("cpp_team", "alice", error));
    EXPECT_TRUE(groups.join_group("cpp_team", "bob", error));
    EXPECT_TRUE(groups.is_member("cpp_team", "bob"));

    EXPECT_FALSE(groups.join_group("cpp_team", "bob", error));
    EXPECT_EQ(error, "[ERROR] Already a member of this group");
}

TEST(GroupServiceTests, LeavesGroupAndDeletesWhenEmpty) {
    chat::GroupService groups;

    std::string error;
    ASSERT_TRUE(groups.create_group("cpp_team", "alice", error));
    EXPECT_TRUE(groups.leave_group("cpp_team", "alice", error));
    EXPECT_FALSE(groups.group_exists("cpp_team"));
}

TEST(GroupServiceTests, DeletesGroupOnlyForOwner) {
    chat::GroupService groups;

    std::string error;
    ASSERT_TRUE(groups.create_group("cpp_team", "alice", error));
    ASSERT_TRUE(groups.join_group("cpp_team", "bob", error));

    EXPECT_FALSE(groups.delete_group("cpp_team", "bob", error));
    EXPECT_EQ(error, "[ERROR] Permission denied");
    EXPECT_TRUE(groups.group_exists("cpp_team"));

    EXPECT_TRUE(groups.delete_group("cpp_team", "alice", error));
    EXPECT_FALSE(groups.group_exists("cpp_team"));
}

TEST(GroupServiceTests, ReturnsBroadcastRecipientsWithoutSender) {
    chat::GroupService groups;

    std::string error;
    ASSERT_TRUE(groups.create_group("cpp_team", "alice", error));
    ASSERT_TRUE(groups.join_group("cpp_team", "bob", error));
    ASSERT_TRUE(groups.join_group("cpp_team", "carol", error));

    EXPECT_EQ(
        groups.broadcast_recipients("cpp_team", "alice", error),
        (std::vector<std::string>{"bob", "carol"})
    );
}

TEST(GroupServiceTests, RejectsBroadcastFromNonMember) {
    chat::GroupService groups;

    std::string error;
    ASSERT_TRUE(groups.create_group("cpp_team", "alice", error));

    const auto recipients = groups.broadcast_recipients("cpp_team", "mallory", error);
    EXPECT_TRUE(recipients.empty());
    EXPECT_EQ(error, "[ERROR] Not a member of this group");
}

TEST(GroupServiceTests, HandlesConcurrentJoinsAndLeaves) {
    chat::GroupService groups;

    std::string error;
    ASSERT_TRUE(groups.create_group("cpp_team", "owner", error));

    std::vector<std::thread> join_threads;
    for (int index = 0; index < 50; ++index) {
        join_threads.emplace_back([&groups, index] {
            std::string local_error;
            groups.join_group("cpp_team", "user_" + std::to_string(index), local_error);
        });
    }

    for (auto& thread : join_threads) {
        thread.join();
    }

    auto members = groups.group_members("cpp_team", error);
    EXPECT_EQ(members.size(), 51);

    std::vector<std::thread> leave_threads;
    for (int index = 0; index < 50; ++index) {
        leave_threads.emplace_back([&groups, index] {
            std::string local_error;
            groups.leave_group("cpp_team", "user_" + std::to_string(index), local_error);
        });
    }

    for (auto& thread : leave_threads) {
        thread.join();
    }

    members = groups.group_members("cpp_team", error);
    EXPECT_EQ(members, std::vector<std::string>{"owner"});
}

TEST(GroupServiceTests, ChatServerGroupMessageDeliversOnlyToOnlineMembers) {
    chat::ChatServer server(0, temporary_user_file("delivery"));
    std::vector<std::string> alice_output;
    std::vector<std::string> bob_output;
    std::vector<std::string> carol_output;

    auto alice = std::make_shared<chat::ClientSession>(server, [&](const std::string& message) {
        alice_output.push_back(message);
    });
    auto bob = std::make_shared<chat::ClientSession>(server, [&](const std::string& message) {
        bob_output.push_back(message);
    });
    auto carol = std::make_shared<chat::ClientSession>(server, [&](const std::string& message) {
        carol_output.push_back(message);
    });

    ASSERT_EQ(server.register_user("alice", "secret"), "[OK] User registered\n");
    ASSERT_EQ(server.register_user("bob", "secret"), "[OK] User registered\n");
    ASSERT_EQ(server.register_user("carol", "secret"), "[OK] User registered\n");

    ASSERT_EQ(server.login_client(alice, "alice", "secret"), "[OK] Logged in as alice\n");
    ASSERT_EQ(server.login_client(bob, "bob", "secret"), "[OK] Logged in as bob\n");

    ASSERT_EQ(server.create_group(alice, "cpp_team"), "[OK] Group created: cpp_team\n");
    ASSERT_EQ(server.join_group(bob, "cpp_team"), "[OK] Joined group: cpp_team\n");

    ASSERT_EQ(server.login_client(carol, "carol", "secret"), "[OK] Logged in as carol\n");
    ASSERT_EQ(server.join_group(carol, "cpp_team"), "[OK] Joined group: cpp_team\n");
    ASSERT_EQ(server.logout_client(carol), "[OK] Logged out\n");

    EXPECT_EQ(
        server.send_group_message(alice, "cpp_team", "Hello group"),
        "[ACK] Message sent to group cpp_team (1 members)\n"
    );

    EXPECT_TRUE(contains_text(bob_output, "[GROUP cpp_team from alice"));
    EXPECT_TRUE(contains_text(bob_output, "Hello group"));
    EXPECT_FALSE(contains_text(alice_output, "Hello group"));
    EXPECT_FALSE(contains_text(carol_output, "Hello group"));
}
