#include "chat/UserService.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <random>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace chat {
namespace {

using json = nlohmann::json;

constexpr std::array<std::uint32_t, 64> kSha256Constants{
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

std::uint32_t rotate_right(std::uint32_t value, std::uint32_t bits) {
    return (value >> bits) | (value << (32 - bits));
}

std::string bytes_to_hex(const std::vector<std::uint8_t>& bytes) {
    std::ostringstream output;
    output << std::hex << std::setfill('0');
    for (const auto byte : bytes) {
        output << std::setw(2) << static_cast<int>(byte);
    }
    return output.str();
}

std::vector<std::uint8_t> sha256(const std::string& input) {
    std::vector<std::uint8_t> data(input.begin(), input.end());
    const std::uint64_t bit_length = static_cast<std::uint64_t>(data.size()) * 8;

    data.push_back(0x80);
    while ((data.size() % 64) != 56) {
        data.push_back(0x00);
    }

    for (int shift = 56; shift >= 0; shift -= 8) {
        data.push_back(static_cast<std::uint8_t>((bit_length >> shift) & 0xff));
    }

    std::array<std::uint32_t, 8> hash{
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    };

    for (std::size_t offset = 0; offset < data.size(); offset += 64) {
        std::array<std::uint32_t, 64> words{};
        for (std::size_t i = 0; i < 16; ++i) {
            const std::size_t index = offset + i * 4;
            words[i] = (static_cast<std::uint32_t>(data[index]) << 24)
                | (static_cast<std::uint32_t>(data[index + 1]) << 16)
                | (static_cast<std::uint32_t>(data[index + 2]) << 8)
                | static_cast<std::uint32_t>(data[index + 3]);
        }

        for (std::size_t i = 16; i < 64; ++i) {
            const auto s0 = rotate_right(words[i - 15], 7) ^ rotate_right(words[i - 15], 18) ^ (words[i - 15] >> 3);
            const auto s1 = rotate_right(words[i - 2], 17) ^ rotate_right(words[i - 2], 19) ^ (words[i - 2] >> 10);
            words[i] = words[i - 16] + s0 + words[i - 7] + s1;
        }

        auto a = hash[0];
        auto b = hash[1];
        auto c = hash[2];
        auto d = hash[3];
        auto e = hash[4];
        auto f = hash[5];
        auto g = hash[6];
        auto h = hash[7];

        for (std::size_t i = 0; i < 64; ++i) {
            const auto s1 = rotate_right(e, 6) ^ rotate_right(e, 11) ^ rotate_right(e, 25);
            const auto choice = (e & f) ^ ((~e) & g);
            const auto temp1 = h + s1 + choice + kSha256Constants[i] + words[i];
            const auto s0 = rotate_right(a, 2) ^ rotate_right(a, 13) ^ rotate_right(a, 22);
            const auto majority = (a & b) ^ (a & c) ^ (b & c);
            const auto temp2 = s0 + majority;

            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }

        hash[0] += a;
        hash[1] += b;
        hash[2] += c;
        hash[3] += d;
        hash[4] += e;
        hash[5] += f;
        hash[6] += g;
        hash[7] += h;
    }

    std::vector<std::uint8_t> digest;
    digest.reserve(32);
    for (const auto value : hash) {
        digest.push_back(static_cast<std::uint8_t>((value >> 24) & 0xff));
        digest.push_back(static_cast<std::uint8_t>((value >> 16) & 0xff));
        digest.push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
        digest.push_back(static_cast<std::uint8_t>(value & 0xff));
    }
    return digest;
}

std::string random_salt() {
    std::array<std::uint8_t, 16> salt{};
    std::random_device random;
    for (auto& byte : salt) {
        byte = static_cast<std::uint8_t>(random());
    }

    return bytes_to_hex({salt.begin(), salt.end()});
}

}

UserService::UserService(std::filesystem::path storage_path)
    : storage_path_(std::move(storage_path)) {
    load();
}

UserService::UserService(std::shared_ptr<DatabaseManager> database)
    : database_(std::move(database)) {}

bool UserService::register_user(const std::string& username, const std::string& password, std::string& error) {
    if (!is_valid_username(username)) {
        error = "[ERROR] Invalid username";
        return false;
    }

    if (password.empty()) {
        error = "[ERROR] Password cannot be empty";
        return false;
    }

    if (database_ && database_->is_connected()) {
        if (database_->user_exists(username, error)) {
            error = "[ERROR] User already exists";
            return false;
        }

        if (!error.empty()) {
            error = "[ERROR] Database unavailable";
            return false;
        }

        if (!database_->createUser(username, create_password_hash(password), error)) {
            error = error.find("duplicate") != std::string::npos ? "[ERROR] User already exists" : "[ERROR] Database unavailable";
            return false;
        }
        return true;
    }

    std::unique_lock lock(mutex_);
    if (users_.contains(username)) {
        error = "[ERROR] User already exists";
        return false;
    }

    users_.emplace(username, UserRecord{create_password_hash(password), false});
    save();
    return true;
}

bool UserService::authenticate_user(const std::string& username, const std::string& password, std::string& error) const {
    if (database_ && database_->is_connected()) {
        const auto stored_hash = database_->password_hash_for_user(username, error);
        if (!error.empty()) {
            error = "[ERROR] Database unavailable";
            return false;
        }
        if (!stored_hash.has_value()) {
            error = "[ERROR] User not found";
            return false;
        }
        if (!verify_password(password, *stored_hash)) {
            error = "[ERROR] Invalid credentials";
            return false;
        }
        return true;
    }

    std::shared_lock lock(mutex_);
    const auto user = users_.find(username);
    if (user == users_.end()) {
        error = "[ERROR] User not found";
        return false;
    }

    if (!verify_password(password, user->second.password_hash)) {
        error = "[ERROR] Invalid credentials";
        return false;
    }

    return true;
}

bool UserService::login_user(const std::string& username, const std::string& password, std::string& error) {
    if (database_ && database_->is_connected()) {
        if (!authenticate_user(username, password, error)) {
            return false;
        }
        if (!database_->setOnlineStatus(username, true, error)) {
            error = "[ERROR] Database unavailable";
            return false;
        }
        return true;
    }

    std::unique_lock lock(mutex_);
    const auto user = users_.find(username);
    if (user == users_.end()) {
        error = "[ERROR] User not found";
        return false;
    }

    if (!verify_password(password, user->second.password_hash)) {
        error = "[ERROR] Invalid credentials";
        return false;
    }

    if (user->second.online) {
        error = "[ERROR] User already online";
        return false;
    }

    user->second.online = true;
    return true;
}

void UserService::logout_user(const std::string& username) {
    if (database_ && database_->is_connected()) {
        std::string error;
        database_->setOnlineStatus(username, false, error);
        return;
    }

    std::unique_lock lock(mutex_);
    if (auto user = users_.find(username); user != users_.end()) {
        user->second.online = false;
    }
}

bool UserService::user_exists(const std::string& username) const {
    if (database_ && database_->is_connected()) {
        std::string error;
        return database_->user_exists(username, error);
    }

    std::shared_lock lock(mutex_);
    return users_.contains(username);
}

bool UserService::is_online(const std::string& username) const {
    std::shared_lock lock(mutex_);
    const auto user = users_.find(username);
    return user != users_.end() && user->second.online;
}

std::vector<std::string> UserService::registered_users() const {
    std::vector<std::string> users;
    std::shared_lock lock(mutex_);
    users.reserve(users_.size());
    for (const auto& [username, _] : users_) {
        users.push_back(username);
    }
    std::sort(users.begin(), users.end());
    return users;
}

void UserService::load() {
    std::unique_lock lock(mutex_);
    users_.clear();

    if (!std::filesystem::exists(storage_path_)) {
        if (!storage_path_.parent_path().empty()) {
            std::filesystem::create_directories(storage_path_.parent_path());
        }
        save();
        return;
    }

    std::ifstream input(storage_path_);
    if (!input) {
        throw std::runtime_error("Failed to open user storage");
    }

    json document;
    input >> document;

    for (const auto& user : document.value("users", json::array())) {
        const auto username = user.value("username", "");
        const auto password_hash = user.value("password_hash", "");
        if (!username.empty() && !password_hash.empty()) {
            users_[username] = UserRecord{password_hash, false};
        }
    }
}

void UserService::save() const {
    if (!storage_path_.parent_path().empty()) {
        std::filesystem::create_directories(storage_path_.parent_path());
    }

    json document;
    document["users"] = json::array();
    for (const auto& [username, record] : users_) {
        document["users"].push_back({
            {"username", username},
            {"password_hash", record.password_hash}
        });
    }

    std::ofstream output(storage_path_, std::ios::trunc);
    if (!output) {
        throw std::runtime_error("Failed to write user storage");
    }

    output << std::setw(2) << document << '\n';
}

bool UserService::is_valid_username(const std::string& username) {
    return !username.empty() && std::ranges::all_of(username, [](unsigned char character) {
        return std::isalnum(character) || character == '_' || character == '-';
    });
}

std::string UserService::create_password_hash(const std::string& password) {
    const auto salt = random_salt();
    return salt + "$" + bytes_to_hex(sha256(salt + password));
}

bool UserService::verify_password(const std::string& password, const std::string& stored_hash) {
    const auto separator = stored_hash.find('$');
    if (separator == std::string::npos) {
        return false;
    }

    const auto salt = stored_hash.substr(0, separator);
    const auto expected_hash = stored_hash.substr(separator + 1);
    return bytes_to_hex(sha256(salt + password)) == expected_hash;
}

}
