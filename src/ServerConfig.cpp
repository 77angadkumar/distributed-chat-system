#include "chat/ServerConfig.hpp"

#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <stdexcept>

namespace chat {

std::string ServerConfig::database_connection_string() const {
    std::ostringstream connection;
    connection << "host=" << database.host
               << " port=" << database.port
               << " dbname=" << database.database
               << " user=" << database.username
               << " password=" << database.password;
    return connection.str();
}

ServerConfig ServerConfig::load(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("Failed to open server config: " + path.string());
    }

    nlohmann::json document;
    input >> document;

    ServerConfig config;
    config.host = document.value("Host", config.host);
    config.port = document.value("Port", config.port);
    config.database.host = document.value("Database Host", config.database.host);
    config.database.port = document.value("Database Port", config.database.port);
    config.database.database = document.value("Database Name", config.database.database);
    config.database.username = document.value("Database Username", config.database.username);
    config.database.password = document.value("Database Password", config.database.password);
    config.redis.host = document.value("Redis Host", config.redis.host);
    config.redis.port = document.value("Redis Port", config.redis.port);
    return config;
}

}
