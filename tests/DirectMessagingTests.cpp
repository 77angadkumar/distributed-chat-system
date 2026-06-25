#include "chat/ChatServer.hpp"
#include "chat/ClientSession.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <vector>

namespace {

std::filesystem::path temporary_user_file(const std::string& name) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path()
        / ("chat_server_dm_" + name + "_" + std::to_string(stamp) + ".json");
}

bool contains_text(const std::vector<std::string>& messages, const std::string& text) {
    return std::ranges::any_of(messages, [&](const std::string& message) {
        return message.find(text) != std::string::npos;
    });
}

}

TEST(DirectMessagingTests, DeliversDirectMessageToOnlineUser) {
    chat::ChatServer server(0, temporary_user_file("online"));
    std::vector<std::string> alice_output;
    std::vector<std::string> bob_output;

    auto alice = std::make_shared<chat::ClientSession>(server, [&](const std::string& message) {
        alice_output.push_back(message);
    });
    auto bob = std::make_shared<chat::ClientSession>(server, [&](const std::string& message) {
        bob_output.push_back(message);
    });

    EXPECT_EQ(server.register_user("alice", "secret"), "[OK] User registered\n");
    EXPECT_EQ(server.register_user("bob", "secret"), "[OK] User registered\n");
    EXPECT_EQ(server.login_client(alice, "alice", "secret"), "[OK] Logged in as alice\n");
    EXPECT_EQ(server.login_client(bob, "bob", "secret"), "[OK] Logged in as bob\n");

    EXPECT_EQ(server.send_direct_message(alice, "bob", "Hello Bob"), "[ACK] Message delivered to bob\n");
    EXPECT_TRUE(contains_text(bob_output, "[DM from alice"));
    EXPECT_TRUE(contains_text(bob_output, "Hello Bob"));
}

TEST(DirectMessagingTests, QueuesAndDeliversMessageForOfflineUser) {
    chat::ChatServer server(0, temporary_user_file("offline"));
    std::vector<std::string> alice_output;
    std::vector<std::string> bob_output;

    auto alice = std::make_shared<chat::ClientSession>(server, [&](const std::string& message) {
        alice_output.push_back(message);
    });
    auto bob = std::make_shared<chat::ClientSession>(server, [&](const std::string& message) {
        bob_output.push_back(message);
    });

    ASSERT_EQ(server.register_user("alice", "secret"), "[OK] User registered\n");
    ASSERT_EQ(server.register_user("bob", "secret"), "[OK] User registered\n");
    ASSERT_EQ(server.login_client(alice, "alice", "secret"), "[OK] Logged in as alice\n");

    EXPECT_EQ(server.send_direct_message(alice, "bob", "Stored hello"), "[ACK] User offline. Message queued.\n");
    EXPECT_FALSE(contains_text(bob_output, "Stored hello"));

    EXPECT_EQ(server.login_client(bob, "bob", "secret"), "[OK] Logged in as bob\n");
    EXPECT_TRUE(contains_text(bob_output, "[DM from alice"));
    EXPECT_TRUE(contains_text(bob_output, "Stored hello"));
}

TEST(DirectMessagingTests, RejectsInvalidDirectMessageUsage) {
    chat::ChatServer server(0, temporary_user_file("usage"));
    std::vector<std::string> output;
    auto alice = std::make_shared<chat::ClientSession>(server, [&](const std::string& message) {
        output.push_back(message);
    });

    ASSERT_EQ(server.register_user("alice", "secret"), "[OK] User registered\n");
    ASSERT_EQ(server.login_client(alice, "alice", "secret"), "[OK] Logged in as alice\n");

    EXPECT_EQ(server.send_direct_message(alice, "", "hello"), "[ERROR] Usage: /msg <username> <message>\n");
    EXPECT_EQ(server.send_direct_message(alice, "missing", "hello"), "[ERROR] User not found\n");
}
