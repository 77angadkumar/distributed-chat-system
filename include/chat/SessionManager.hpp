#pragma once

#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace chat {

class ClientSession;

class SessionManager {
public:
    bool login(const std::string& username, const std::shared_ptr<ClientSession>& session, std::string& error);
    void logout(const std::string& username);

    [[nodiscard]] bool is_online(const std::string& username) const;
    [[nodiscard]] std::shared_ptr<ClientSession> find_session(const std::string& username) const;
    [[nodiscard]] std::vector<std::string> online_users() const;

private:
    mutable std::shared_mutex mutex_;
    std::unordered_map<std::string, std::weak_ptr<ClientSession>> sessions_;
};

}
