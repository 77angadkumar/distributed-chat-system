#include "chat/ChatServer.hpp"
#include "chat/ClientSession.hpp"
#include "chat/SessionManager.hpp"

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
        / ("chat_server_sessions_" + name + "_" + std::to_string(stamp) + ".json");
}

}

TEST(SessionManagerTests, LoginAndLogoutTracksOnlineUsers) {
    chat::ChatServer server(0, temporary_user_file("online"));
    chat::SessionManager sessions;
    auto alice = std::make_shared<chat::ClientSession>(server, [](const std::string&) {});

    std::string error;
    EXPECT_TRUE(sessions.login("alice", alice, error));
    EXPECT_TRUE(sessions.is_online("alice"));
    EXPECT_EQ(sessions.online_users(), std::vector<std::string>{"alice"});

    sessions.logout("alice");
    EXPECT_FALSE(sessions.is_online("alice"));
    EXPECT_TRUE(sessions.online_users().empty());
}

TEST(SessionManagerTests, PreventsDuplicateLogin) {
    chat::ChatServer server(0, temporary_user_file("duplicate"));
    chat::SessionManager sessions;
    auto first = std::make_shared<chat::ClientSession>(server, [](const std::string&) {});
    auto second = std::make_shared<chat::ClientSession>(server, [](const std::string&) {});

    std::string error;
    ASSERT_TRUE(sessions.login("alice", first, error));
    EXPECT_FALSE(sessions.login("alice", second, error));
    EXPECT_EQ(error, "[ERROR] User already online");
}
