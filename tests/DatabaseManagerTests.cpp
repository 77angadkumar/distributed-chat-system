#include "chat/DatabaseManager.hpp"

#include <cstdlib>
#include <fstream>
#include <gtest/gtest.h>
#include <memory>
#include <sstream>
#include <string>

namespace {

std::string test_connection_string() {
    const char* value = std::getenv("CHAT_TEST_DATABASE_URL");
    return value == nullptr ? "" : value;
}

std::string load_schema() {
    std::ifstream input("database/schema.sql");
    std::ostringstream output;
    output << input.rdbuf();
    return output.str();
}

std::unique_ptr<chat::DatabaseManager> connected_database_or_skip() {
    const auto connection_string = test_connection_string();
    if (connection_string.empty()) {
        return nullptr;
    }

    auto database = std::make_unique<chat::DatabaseManager>(connection_string);
    std::string error;
    if (!database->connect(error)) {
        return nullptr;
    }
    database->initialize_schema(load_schema(), error);
    return database;
}

}

TEST(DatabaseManagerTests, ConnectsToDatabase) {
    auto database = connected_database_or_skip();
    if (!database) {
        GTEST_SKIP() << "CHAT_TEST_DATABASE_URL is not set or database is unavailable";
    }
    EXPECT_TRUE(database->is_connected());
}

TEST(DatabaseManagerTests, RegistersAndAuthenticatesUser) {
    auto database = connected_database_or_skip();
    if (!database) {
        GTEST_SKIP() << "CHAT_TEST_DATABASE_URL is not set or database is unavailable";
    }
    const std::string username = "db_user_auth";
    std::string error;

    database->execute("DELETE FROM users WHERE username = $1", {username}, error);
    ASSERT_TRUE(database->createUser(username, "hash", error)) << error;

    const auto stored_hash = database->password_hash_for_user(username, error);
    ASSERT_TRUE(stored_hash.has_value()) << error;
    EXPECT_EQ(*stored_hash, "hash");
    EXPECT_TRUE(database->authenticate(username, "hash", error));
}

TEST(DatabaseManagerTests, PersistsMessagesAndHistory) {
    auto database = connected_database_or_skip();
    if (!database) {
        GTEST_SKIP() << "CHAT_TEST_DATABASE_URL is not set or database is unavailable";
    }
    std::string error;

    database->execute("DELETE FROM users WHERE username IN ($1, $2)", {"db_sender", "db_receiver"}, error);
    ASSERT_TRUE(database->createUser("db_sender", "hash", error)) << error;
    ASSERT_TRUE(database->createUser("db_receiver", "hash", error)) << error;
    ASSERT_TRUE(database->saveMessage("db_sender", std::optional<std::string>{"db_receiver"}, std::nullopt, "hello from db", false, error)) << error;

    const auto history = database->loadMessagesBetween("db_sender", "db_receiver", 10, error);
    ASSERT_FALSE(history.empty()) << error;
    EXPECT_EQ(history.back().content, "hello from db");
}

TEST(DatabaseManagerTests, PersistsGroups) {
    auto database = connected_database_or_skip();
    if (!database) {
        GTEST_SKIP() << "CHAT_TEST_DATABASE_URL is not set or database is unavailable";
    }
    std::string error;

    database->execute("DELETE FROM users WHERE username IN ($1, $2)", {"db_owner", "db_member"}, error);
    ASSERT_TRUE(database->createUser("db_owner", "hash", error)) << error;
    ASSERT_TRUE(database->createUser("db_member", "hash", error)) << error;
    database->deleteGroup("db_group", error);

    ASSERT_TRUE(database->createGroup("db_group", "db_owner", error)) << error;
    ASSERT_TRUE(database->joinGroup("db_group", "db_member", error)) << error;

    const auto members = database->loadGroupMembers("db_group", error);
    EXPECT_GE(members.size(), 2U);
}

TEST(DatabaseManagerTests, RollsBackTransactions) {
    auto database = connected_database_or_skip();
    if (!database) {
        GTEST_SKIP() << "CHAT_TEST_DATABASE_URL is not set or database is unavailable";
    }
    std::string error;

    ASSERT_TRUE(database->beginTransaction(error)) << error;
    ASSERT_TRUE(database->createUser("db_rollback_user", "hash", error)) << error;
    ASSERT_TRUE(database->rollback(error)) << error;

    EXPECT_FALSE(database->user_exists("db_rollback_user", error));
}
