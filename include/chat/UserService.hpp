#pragma once

#include "chat/DatabaseManager.hpp"

#include <filesystem>
#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace chat {

class UserService {
public:
    explicit UserService(std::filesystem::path storage_path = "data/users.json");
    explicit UserService(std::shared_ptr<DatabaseManager> database);

    bool register_user(const std::string& username, const std::string& password, std::string& error);
    bool authenticate_user(const std::string& username, const std::string& password, std::string& error) const;
    bool login_user(const std::string& username, const std::string& password, std::string& error);
    void logout_user(const std::string& username);

    [[nodiscard]] bool user_exists(const std::string& username) const;
    [[nodiscard]] bool is_online(const std::string& username) const;
    [[nodiscard]] std::vector<std::string> registered_users() const;

private:
    struct UserRecord {
        std::string password_hash;
        bool online = false;
    };

    void load();
    void save() const;

    static bool is_valid_username(const std::string& username);
    static std::string create_password_hash(const std::string& password);
    static bool verify_password(const std::string& password, const std::string& stored_hash);

    std::filesystem::path storage_path_;
    std::shared_ptr<DatabaseManager> database_;
    mutable std::shared_mutex mutex_;
    std::unordered_map<std::string, UserRecord> users_;
};

}
