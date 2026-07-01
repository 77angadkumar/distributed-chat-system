#include "chat/Group.hpp"

#include <algorithm>

namespace chat {

Group::Group(std::string group_name, std::string owner, std::string created_at)
    : group_name_(std::move(group_name)),
      owner_(std::move(owner)),
      created_at_(std::move(created_at)) {
    members_.insert(owner_);
}

const std::string& Group::group_name() const {
    return group_name_;
}

const std::string& Group::owner() const {
    return owner_;
}

const std::string& Group::created_at() const {
    return created_at_;
}

const std::unordered_set<std::string>& Group::members() const {
    return members_;
}

bool Group::addMember(const std::string& username) {
    return members_.insert(username).second;
}

bool Group::removeMember(const std::string& username) {
    return members_.erase(username) > 0;
}

bool Group::hasMember(const std::string& username) const {
    return members_.contains(username);
}

std::vector<std::string> Group::broadcast(const std::string& sender) const {
    std::vector<std::string> recipients;
    recipients.reserve(members_.size());

    for (const auto& member : members_) {
        if (member != sender) {
            recipients.push_back(member);
        }
    }

    std::sort(recipients.begin(), recipients.end());
    return recipients;
}

std::size_t Group::memberCount() const {
    return members_.size();
}

bool Group::empty() const {
    return members_.empty();
}

void Group::assignOwner(std::string owner) {
    owner_ = std::move(owner);
}

}
