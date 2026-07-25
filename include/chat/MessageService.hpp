#pragma once

#include "chat/DatabaseManager.hpp"
#include "chat/Message.hpp"

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace chat {

class MessageService {
public:
    explicit MessageService(std::shared_ptr<DatabaseManager> database = nullptr);

    bool save_direct_message(const Message& message, bool delivered, std::string& error);
    bool save_group_message(const std::string& group_name, const Message& message, bool delivered, std::string& error);
    std::vector<Message> load_offline_messages(const std::string& username, std::string& error);
    bool mark_delivered(const std::string& username, std::string& error);

    std::vector<Message> history(const std::string& username, std::size_t limit, std::string& error) const;
    std::vector<Message> history_with_user(const std::string& first_user, const std::string& second_user, std::size_t limit, std::string& error) const;
    std::vector<Message> group_history(const std::string& group_name, std::size_t limit, std::string& error) const;

private:
    std::shared_ptr<DatabaseManager> database_;
    mutable std::mutex fallback_mutex_;
    std::vector<Message> fallback_messages_;
    std::unordered_map<std::string, std::vector<Message>> fallback_offline_messages_;
};

}
