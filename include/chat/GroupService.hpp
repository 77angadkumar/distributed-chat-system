#pragma once

#include "chat/DatabaseManager.hpp"
#include "chat/Group.hpp"

#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace chat {

class GroupService {
public:
    explicit GroupService(std::shared_ptr<DatabaseManager> database = nullptr);

    bool create_group(const std::string& group_name, const std::string& owner, std::string& error);
    bool delete_group(const std::string& group_name, const std::string& requester, std::string& error);
    bool join_group(const std::string& group_name, const std::string& username, std::string& error);
    bool leave_group(const std::string& group_name, const std::string& username, std::string& error);

    [[nodiscard]] bool group_exists(const std::string& group_name) const;
    [[nodiscard]] bool is_member(const std::string& group_name, const std::string& username) const;
    [[nodiscard]] std::vector<std::string> list_groups() const;
    [[nodiscard]] std::vector<std::string> group_members(const std::string& group_name, std::string& error) const;
    [[nodiscard]] std::vector<std::string> joined_groups(const std::string& username) const;
    [[nodiscard]] std::vector<std::string> broadcast_recipients(
        const std::string& group_name,
        const std::string& sender,
        std::string& error
    ) const;

    void remove_user_from_all_groups(const std::string& username);
    void load_from_database();

private:
    static bool is_valid_group_name(const std::string& group_name);
    static std::string current_timestamp();
    void remove_member_unlocked(const std::string& group_name, const std::string& username);
    void delete_group_unlocked(const std::string& group_name);
    void repair_owner_unlocked(Group& group);
    std::shared_ptr<DatabaseManager> database_;
    mutable std::shared_mutex mutex_;
    std::unordered_map<std::string, Group> groups_;
    std::unordered_map<std::string, std::unordered_set<std::string>> user_groups_;
};

}
