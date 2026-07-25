#include "chat/MessageService.hpp"

#include <algorithm>

namespace chat {

MessageService::MessageService(std::shared_ptr<DatabaseManager> database)
    : database_(std::move(database)) {}

bool MessageService::save_direct_message(const Message& message, bool delivered, std::string& error) {
    if (database_ && database_->is_connected()) {
        return database_->saveMessage(message.sender, message.recipient, std::nullopt, message.content, delivered, error);
    }

    std::lock_guard lock(fallback_mutex_);
    fallback_messages_.push_back(message);
    if (!delivered) {
        fallback_offline_messages_[message.recipient].push_back(message);
    }
    return true;
}

bool MessageService::save_group_message(const std::string& group_name, const Message& message, bool delivered, std::string& error) {
    if (database_ && database_->is_connected()) {
        return database_->saveMessage(message.sender, std::nullopt, group_name, message.content, delivered, error);
    }

    std::lock_guard lock(fallback_mutex_);
    fallback_messages_.push_back({message.sender, group_name, message.timestamp, message.content});
    return true;
}

std::vector<Message> MessageService::load_offline_messages(const std::string& username, std::string& error) {
    if (database_ && database_->is_connected()) {
        return database_->loadUndeliveredMessages(username, error);
    }

    std::lock_guard lock(fallback_mutex_);
    if (auto messages = fallback_offline_messages_.find(username); messages != fallback_offline_messages_.end()) {
        return messages->second;
    }
    return {};
}

bool MessageService::mark_delivered(const std::string& username, std::string& error) {
    if (database_ && database_->is_connected()) {
        return database_->markMessagesDelivered(username, error);
    }

    std::lock_guard lock(fallback_mutex_);
    fallback_offline_messages_.erase(username);
    return true;
}

std::vector<Message> MessageService::history(const std::string& username, std::size_t limit, std::string& error) const {
    if (database_ && database_->is_connected()) {
        return database_->loadMessages(username, limit, error);
    }

    std::lock_guard lock(fallback_mutex_);
    std::vector<Message> messages;
    for (const auto& message : fallback_messages_) {
        if (message.sender == username || message.recipient == username) {
            messages.push_back(message);
        }
    }
    if (messages.size() > limit) {
        messages.erase(messages.begin(), messages.end() - static_cast<std::ptrdiff_t>(limit));
    }
    return messages;
}

std::vector<Message> MessageService::history_with_user(const std::string& first_user, const std::string& second_user, std::size_t limit, std::string& error) const {
    if (database_ && database_->is_connected()) {
        return database_->loadMessagesBetween(first_user, second_user, limit, error);
    }

    std::lock_guard lock(fallback_mutex_);
    std::vector<Message> messages;
    for (const auto& message : fallback_messages_) {
        const bool first_to_second = message.sender == first_user && message.recipient == second_user;
        const bool second_to_first = message.sender == second_user && message.recipient == first_user;
        if (first_to_second || second_to_first) {
            messages.push_back(message);
        }
    }
    if (messages.size() > limit) {
        messages.erase(messages.begin(), messages.end() - static_cast<std::ptrdiff_t>(limit));
    }
    return messages;
}

std::vector<Message> MessageService::group_history(const std::string& group_name, std::size_t limit, std::string& error) const {
    if (database_ && database_->is_connected()) {
        return database_->loadGroupMessages(group_name, limit, error);
    }

    std::lock_guard lock(fallback_mutex_);
    std::vector<Message> messages;
    for (const auto& message : fallback_messages_) {
        if (message.recipient == group_name) {
            messages.push_back(message);
        }
    }
    if (messages.size() > limit) {
        messages.erase(messages.begin(), messages.end() - static_cast<std::ptrdiff_t>(limit));
    }
    return messages;
}

}
