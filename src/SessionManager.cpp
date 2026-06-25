#include "chat/SessionManager.hpp"

#include "chat/ClientSession.hpp"

#include <algorithm>
#include <mutex>

namespace chat {

bool SessionManager::login(const std::string& username, const std::shared_ptr<ClientSession>& session, std::string& error) {
    std::unique_lock lock(mutex_);

    const auto existing = sessions_.find(username);
    if (existing != sessions_.end() && !existing->second.expired()) {
        error = "[ERROR] User already online";
        return false;
    }

    sessions_[username] = session;
    return true;
}

void SessionManager::logout(const std::string& username) {
    std::unique_lock lock(mutex_);
    sessions_.erase(username);
}

bool SessionManager::is_online(const std::string& username) const {
    std::shared_lock lock(mutex_);
    const auto session = sessions_.find(username);
    return session != sessions_.end() && !session->second.expired();
}

std::shared_ptr<ClientSession> SessionManager::find_session(const std::string& username) const {
    std::shared_lock lock(mutex_);
    const auto session = sessions_.find(username);
    if (session == sessions_.end()) {
        return nullptr;
    }

    return session->second.lock();
}

std::vector<std::string> SessionManager::online_users() const {
    std::vector<std::string> users;
    std::shared_lock lock(mutex_);

    for (const auto& [username, session] : sessions_) {
        if (!session.expired()) {
            users.push_back(username);
        }
    }

    std::sort(users.begin(), users.end());
    return users;
}

}
