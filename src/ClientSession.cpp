#include "chat/ClientSession.hpp"

#include "chat/ChatServer.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <sstream>

namespace chat {
namespace {

std::string trim_left(std::string value) {
    value.erase(value.begin(), std::ranges::find_if(value, [](unsigned char character) {
        return !std::isspace(character);
    }));
    return value;
}

std::size_t parse_limit_or_default(const std::string& value, std::size_t fallback) {
    if (value.empty()) {
        return fallback;
    }

    std::size_t limit = fallback;
    const auto* begin = value.data();
    const auto* end = value.data() + value.size();
    const auto [_, error] = std::from_chars(begin, end, limit);
    return error == std::errc{} && limit > 0 ? limit : fallback;
}

}

ClientSession::ClientSession(SocketHandle socket, ChatServer& server)
    : socket_(socket), server_(server) {}

ClientSession::ClientSession(ChatServer& server, MessageWriter writer)
    : server_(server), writer_(std::move(writer)) {}

ClientSession::~ClientSession() {
    disconnect();
}

void ClientSession::run() {
    auto self = shared_from_this();

    send_message("Welcome. Use /register <username> <password> or /login <username> <password>.\n");

    std::string line;
    while (receive_line(line)) {
        if (line.empty()) {
            continue;
        }

        handle_line(line);
    }

    server_.remove_client(self);
}

void ClientSession::send_message(const std::string& message) {
    std::lock_guard lock(send_mutex_);
    send_all(message);
}

void ClientSession::disconnect() {
    std::lock_guard lock(send_mutex_);
    if (socket_ != invalid_socket) {
        shutdown_socket(socket_);
        close_socket(socket_);
        socket_ = invalid_socket;
    }
}

std::string ClientSession::username() const {
    std::lock_guard lock(state_mutex_);
    return username_;
}

bool ClientSession::is_authenticated() const {
    std::lock_guard lock(state_mutex_);
    return !username_.empty();
}

void ClientSession::set_username(std::string username) {
    std::lock_guard lock(state_mutex_);
    username_ = std::move(username);
}

void ClientSession::clear_username() {
    std::lock_guard lock(state_mutex_);
    username_.clear();
}

void ClientSession::handle_line(const std::string& line) {
    if (line.starts_with('/')) {
        handle_command(line);
        return;
    }

    if (!is_authenticated()) {
        send_message("[ERROR] Login required\n");
        return;
    }

    auto self = shared_from_this();
    server_.broadcast_chat(username() + ": " + line + "\n", self);
}

void ClientSession::handle_command(const std::string& line) {
    auto self = shared_from_this();
    std::istringstream input(line);
    std::string command;
    input >> command;

    if (command == "/register") {
        std::string username;
        std::string password;
        input >> username >> password;
        if (username.empty() || password.empty()) {
            send_message("[ERROR] Usage: /register <username> <password>\n");
            return;
        }

        send_message(server_.register_user(username, password));
        return;
    }

    if (command == "/login") {
        std::string username;
        std::string password;
        input >> username >> password;
        if (username.empty() || password.empty()) {
            send_message("[ERROR] Usage: /login <username> <password>\n");
            return;
        }

        const auto response = server_.login_client(self, username, password);
        send_message(response);
        if (response.starts_with("[OK]")) {
            server_.deliver_queued_messages(username, self);
        }
        return;
    }

    if (command == "/logout") {
        send_message(server_.logout_client(self));
        return;
    }

    if (command == "/users") {
        send_message(server_.list_online_users());
        return;
    }

    if (command == "/msg") {
        std::string recipient;
        input >> recipient;

        std::string content;
        std::getline(input, content);
        content = trim_left(content);

        send_message(server_.send_direct_message(self, recipient, content));
        return;
    }

    if (command == "/create-group") {
        std::string group_name;
        input >> group_name;
        if (group_name.empty()) {
            send_message("[ERROR] Invalid command syntax\n");
            return;
        }

        send_message(server_.create_group(self, group_name));
        return;
    }

    if (command == "/join") {
        std::string group_name;
        input >> group_name;
        if (group_name.empty()) {
            send_message("[ERROR] Invalid command syntax\n");
            return;
        }

        send_message(server_.join_group(self, group_name));
        return;
    }

    if (command == "/leave") {
        std::string group_name;
        input >> group_name;
        if (group_name.empty()) {
            send_message("[ERROR] Invalid command syntax\n");
            return;
        }

        send_message(server_.leave_group(self, group_name));
        return;
    }

    if (command == "/groups") {
        send_message(server_.list_groups());
        return;
    }

    if (command == "/group-members") {
        std::string group_name;
        input >> group_name;
        if (group_name.empty()) {
            send_message("[ERROR] Invalid command syntax\n");
            return;
        }

        send_message(server_.group_members(group_name));
        return;
    }

    if (command == "/delete-group") {
        std::string group_name;
        input >> group_name;
        if (group_name.empty()) {
            send_message("[ERROR] Invalid command syntax\n");
            return;
        }

        send_message(server_.delete_group(self, group_name));
        return;
    }

    if (command == "/groupmsg") {
        std::string group_name;
        input >> group_name;

        std::string content;
        std::getline(input, content);
        content = trim_left(content);

        if (group_name.empty() || content.empty()) {
            send_message("[ERROR] Invalid command syntax\n");
            return;
        }

        send_message(server_.send_group_message(self, group_name, content));
        return;
    }

    if (command == "/history") {
        std::string username_or_limit;
        std::string limit_value;
        input >> username_or_limit >> limit_value;

        if (username_or_limit.empty()) {
            send_message(server_.history(self));
            return;
        }

        const bool first_arg_is_number = std::ranges::all_of(username_or_limit, [](unsigned char character) {
            return std::isdigit(character);
        });

        if (first_arg_is_number) {
            send_message(server_.history(self, parse_limit_or_default(username_or_limit, 50)));
            return;
        }

        send_message(server_.history_with_user(self, username_or_limit, parse_limit_or_default(limit_value, 50)));
        return;
    }

    if (command == "/history-group") {
        std::string group_name;
        std::string limit_value;
        input >> group_name >> limit_value;

        if (group_name.empty()) {
            send_message("[ERROR] Invalid command syntax\n");
            return;
        }

        send_message(server_.group_history(group_name, parse_limit_or_default(limit_value, 50)));
        return;
    }

    send_message("[ERROR] Unknown command\n");
}

bool ClientSession::receive_line(std::string& line) {
    line.clear();

    char buffer{};
    while (true) {
        const int bytes_received = recv(socket_, &buffer, 1, 0);
        if (bytes_received <= 0) {
            return false;
        }

        if (buffer == '\n') {
            return true;
        }

        if (buffer != '\r') {
            line.push_back(buffer);
        }
    }
}

bool ClientSession::send_all(const std::string& message) {
    if (writer_) {
        writer_(message);
        return true;
    }

    const char* data = message.data();
    int remaining = static_cast<int>(message.size());

    while (remaining > 0) {
        const int sent = send(socket_, data, remaining, 0);
        if (sent <= 0) {
            return false;
        }

        data += sent;
        remaining -= sent;
    }

    return true;
}

}
