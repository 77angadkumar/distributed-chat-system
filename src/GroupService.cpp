#include "chat/GroupService.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <mutex>
#include <sstream>

namespace chat {

GroupService::GroupService(std::shared_ptr<DatabaseManager> database)
    : database_(std::move(database)) {
    load_from_database();
}

bool GroupService::create_group(const std::string& group_name, const std::string& owner, std::string& error) {
    if (!is_valid_group_name(group_name)) {
        error = "[ERROR] Invalid command syntax";
        return false;
    }

    std::unique_lock lock(mutex_);
    if (groups_.contains(group_name)) {
        error = "[ERROR] Group already exists";
        return false;
    }

    if (database_ && database_->is_connected() && !database_->createGroup(group_name, owner, error)) {
        error = error.find("duplicate") != std::string::npos ? "[ERROR] Group already exists" : "[ERROR] Database unavailable";
        return false;
    }

    groups_.emplace(group_name, Group{group_name, owner, current_timestamp()});
    user_groups_[owner].insert(group_name);
    return true;
}

bool GroupService::delete_group(const std::string& group_name, const std::string& requester, std::string& error) {
    std::unique_lock lock(mutex_);
    const auto group = groups_.find(group_name);
    if (group == groups_.end()) {
        error = "[ERROR] Group not found";
        return false;
    }

    if (group->second.owner() != requester) {
        error = "[ERROR] Permission denied";
        return false;
    }

    if (database_ && database_->is_connected() && !database_->deleteGroup(group_name, error)) {
        error = "[ERROR] Database unavailable";
        return false;
    }

    delete_group_unlocked(group_name);
    return true;
}

bool GroupService::join_group(const std::string& group_name, const std::string& username, std::string& error) {
    std::unique_lock lock(mutex_);
    const auto group = groups_.find(group_name);
    if (group == groups_.end()) {
        error = "[ERROR] Group not found";
        return false;
    }

    if (!group->second.addMember(username)) {
        error = "[ERROR] Already a member of this group";
        return false;
    }

    if (database_ && database_->is_connected() && !database_->joinGroup(group_name, username, error)) {
        group->second.removeMember(username);
        error = "[ERROR] Database unavailable";
        return false;
    }

    user_groups_[username].insert(group_name);
    return true;
}

bool GroupService::leave_group(const std::string& group_name, const std::string& username, std::string& error) {
    std::unique_lock lock(mutex_);
    const auto group = groups_.find(group_name);
    if (group == groups_.end()) {
        error = "[ERROR] Group not found";
        return false;
    }

    if (!group->second.hasMember(username)) {
        error = "[ERROR] Not a member of this group";
        return false;
    }

    if (database_ && database_->is_connected() && !database_->leaveGroup(group_name, username, error)) {
        error = "[ERROR] Database unavailable";
        return false;
    }

    remove_member_unlocked(group_name, username);
    return true;
}

bool GroupService::group_exists(const std::string& group_name) const {
    std::shared_lock lock(mutex_);
    return groups_.contains(group_name);
}

bool GroupService::is_member(const std::string& group_name, const std::string& username) const {
    std::shared_lock lock(mutex_);
    const auto group = groups_.find(group_name);
    return group != groups_.end() && group->second.hasMember(username);
}

std::vector<std::string> GroupService::list_groups() const {
    std::vector<std::string> groups;
    std::shared_lock lock(mutex_);
    groups.reserve(groups_.size());

    for (const auto& [group_name, _] : groups_) {
        groups.push_back(group_name);
    }

    std::sort(groups.begin(), groups.end());
    return groups;
}

std::vector<std::string> GroupService::group_members(const std::string& group_name, std::string& error) const {
    std::shared_lock lock(mutex_);
    const auto group = groups_.find(group_name);
    if (group == groups_.end()) {
        error = "[ERROR] Group not found";
        return {};
    }

    std::vector<std::string> members(group->second.members().begin(), group->second.members().end());
    std::sort(members.begin(), members.end());
    return members;
}

std::vector<std::string> GroupService::joined_groups(const std::string& username) const {
    std::shared_lock lock(mutex_);
    const auto groups = user_groups_.find(username);
    if (groups == user_groups_.end()) {
        return {};
    }

    std::vector<std::string> joined(groups->second.begin(), groups->second.end());
    std::sort(joined.begin(), joined.end());
    return joined;
}

std::vector<std::string> GroupService::broadcast_recipients(
    const std::string& group_name,
    const std::string& sender,
    std::string& error
) const {
    std::shared_lock lock(mutex_);
    const auto group = groups_.find(group_name);
    if (group == groups_.end()) {
        error = "[ERROR] Group not found";
        return {};
    }

    if (!group->second.hasMember(sender)) {
        error = "[ERROR] Not a member of this group";
        return {};
    }

    return group->second.broadcast(sender);
}

void GroupService::remove_user_from_all_groups(const std::string& username) {
    std::unique_lock lock(mutex_);
    const auto joined = user_groups_.find(username);
    if (joined == user_groups_.end()) {
        return;
    }

    const std::vector<std::string> group_names(joined->second.begin(), joined->second.end());
    for (const auto& group_name : group_names) {
        if (database_ && database_->is_connected()) {
            std::string error;
            database_->leaveGroup(group_name, username, error);
        }
        remove_member_unlocked(group_name, username);
    }
}

bool GroupService::is_valid_group_name(const std::string& group_name) {
    return !group_name.empty() && std::ranges::all_of(group_name, [](unsigned char character) {
        return std::isalnum(character) || character == '_' || character == '-';
    });
}

std::string GroupService::current_timestamp() {
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);

    std::tm local_time{};
#ifdef _WIN32
    localtime_s(&local_time, &time);
#else
    localtime_r(&time, &local_time);
#endif

    std::ostringstream output;
    output << std::put_time(&local_time, "%Y-%m-%d %H:%M:%S");
    return output.str();
}

void GroupService::remove_member_unlocked(const std::string& group_name, const std::string& username) {
    auto group = groups_.find(group_name);
    if (group == groups_.end()) {
        return;
    }

    group->second.removeMember(username);
    if (auto user_groups = user_groups_.find(username); user_groups != user_groups_.end()) {
        user_groups->second.erase(group_name);
        if (user_groups->second.empty()) {
            user_groups_.erase(user_groups);
        }
    }

    if (group->second.empty()) {
        groups_.erase(group);
        return;
    }

    repair_owner_unlocked(group->second);
}

void GroupService::delete_group_unlocked(const std::string& group_name) {
    const auto group = groups_.find(group_name);
    if (group == groups_.end()) {
        return;
    }

    for (const auto& member : group->second.members()) {
        if (auto user_groups = user_groups_.find(member); user_groups != user_groups_.end()) {
            user_groups->second.erase(group_name);
            if (user_groups->second.empty()) {
                user_groups_.erase(user_groups);
            }
        }
    }

    groups_.erase(group);
}

void GroupService::repair_owner_unlocked(Group& group) {
    if (group.hasMember(group.owner())) {
        return;
    }

    std::vector<std::string> members(group.members().begin(), group.members().end());
    std::sort(members.begin(), members.end());
    group.assignOwner(members.front());
}

void GroupService::load_from_database() {
    if (!database_ || !database_->is_connected()) {
        return;
    }

    std::string error;
    const auto group_names = database_->loadGroups(error);
    if (!error.empty()) {
        return;
    }

    std::unique_lock lock(mutex_);
    groups_.clear();
    user_groups_.clear();

    for (const auto& group_name : group_names) {
        auto owner = database_->groupOwner(group_name, error);
        if (!owner.has_value()) {
            continue;
        }

        Group group(group_name, *owner, current_timestamp());
        const auto members = database_->loadGroupMembers(group_name, error);
        for (const auto& member : members) {
            group.addMember(member);
            user_groups_[member].insert(group_name);
        }
        groups_.emplace(group_name, std::move(group));
    }
}

}
