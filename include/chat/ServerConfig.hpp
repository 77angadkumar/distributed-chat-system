#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace chat {

struct DatabaseConfig {
    std::string host = "localhost";
    std::uint16_t port = 5432;
    std::string database = "chat_server";
    std::string username = "chat_user";
    std::string password = "chat_password";
};

struct RedisConfig {
    std::string host = "localhost";
    std::uint16_t port = 6379;
};

struct ServerConfig {
    std::string host = "0.0.0.0";
    std::uint16_t port = 5000;
    DatabaseConfig database;
    RedisConfig redis;

    [[nodiscard]] std::string database_connection_string() const;
    static ServerConfig load(const std::filesystem::path& path);
};

}
