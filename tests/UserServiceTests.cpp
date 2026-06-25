#include "chat/UserService.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <string>

namespace {

std::filesystem::path temporary_user_file(const std::string& name) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path()
        / ("chat_server_" + name + "_" + std::to_string(stamp) + ".json");
}

}

TEST(UserServiceTests, RegistersUserWithHashedPassword) {
    const auto path = temporary_user_file("register");
    chat::UserService users(path);

    std::string error;
    EXPECT_TRUE(users.register_user("alice", "secret", error));
    EXPECT_TRUE(users.user_exists("alice"));

    std::ifstream input(path);
    nlohmann::json document;
    input >> document;

    const auto stored_hash = document["users"][0]["password_hash"].get<std::string>();
    EXPECT_NE(stored_hash, "secret");
    EXPECT_NE(stored_hash.find('$'), std::string::npos);
}

TEST(UserServiceTests, RejectsDuplicateRegistration) {
    const auto path = temporary_user_file("duplicate");
    chat::UserService users(path);

    std::string error;
    ASSERT_TRUE(users.register_user("alice", "secret", error));
    EXPECT_FALSE(users.register_user("alice", "other", error));
    EXPECT_EQ(error, "[ERROR] User already exists");
}

TEST(UserServiceTests, ValidatesPassword) {
    const auto path = temporary_user_file("password");
    chat::UserService users(path);

    std::string error;
    ASSERT_TRUE(users.register_user("alice", "secret", error));

    EXPECT_TRUE(users.authenticate_user("alice", "secret", error));
    EXPECT_FALSE(users.authenticate_user("alice", "wrong", error));
    EXPECT_EQ(error, "[ERROR] Invalid credentials");
}

TEST(UserServiceTests, LoginLogoutTracksOnlineStatus) {
    const auto path = temporary_user_file("status");
    chat::UserService users(path);

    std::string error;
    ASSERT_TRUE(users.register_user("alice", "secret", error));

    EXPECT_TRUE(users.login_user("alice", "secret", error));
    EXPECT_TRUE(users.is_online("alice"));

    EXPECT_FALSE(users.login_user("alice", "secret", error));
    EXPECT_EQ(error, "[ERROR] User already online");

    users.logout_user("alice");
    EXPECT_FALSE(users.is_online("alice"));
}
