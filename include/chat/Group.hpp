#pragma once

#include <string>
#include <unordered_set>
#include <vector>

namespace chat {

class Group {
public:
    Group(std::string group_name, std::string owner, std::string created_at);

    [[nodiscard]] const std::string& group_name() const;
    [[nodiscard]] const std::string& owner() const;
    [[nodiscard]] const std::string& created_at() const;
    [[nodiscard]] const std::unordered_set<std::string>& members() const;

    bool addMember(const std::string& username);
    bool removeMember(const std::string& username);
    [[nodiscard]] bool hasMember(const std::string& username) const;
    [[nodiscard]] std::vector<std::string> broadcast(const std::string& sender) const;
    [[nodiscard]] std::size_t memberCount() const;
    [[nodiscard]] bool empty() const;

    void assignOwner(std::string owner);

private:
    std::string group_name_;
    std::string owner_;
    std::unordered_set<std::string> members_;
    std::string created_at_;
};

}
