#include "chat/ClientSession.hpp"

#include "chat/ChatServer.hpp"

#include <algorithm>
#include <iostream>

namespace chat {

ClientSession::ClientSession(SocketHandle socket, ChatServer& server)
    : socket_(socket), server_(server) {}

ClientSession::~ClientSession() {
    disconnect();
}

void ClientSession::run() {
    auto self = shared_from_this();

    if (!login()) {
        return;
    }

    server_.register_client(self);
    send_message("Welcome, " + username_ + ". Type messages and press Enter.\n");

    std::string line;
    while (receive_line(line)) {
        if (line.empty()) {
            continue;
        }

        server_.broadcast(username_ + ": " + line + "\n", self);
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

const std::string& ClientSession::username() const {
    return username_;
}

bool ClientSession::login() {
    if (!send_all("Enter username: ")) {
        return false;
    }

    std::string name;
    if (!receive_line(name)) {
        return false;
    }

    name.erase(std::remove_if(name.begin(), name.end(), [](unsigned char c) {
        return c == '\r' || c == '\n';
    }), name.end());

    if (name.empty()) {
        send_all("Username cannot be empty.\n");
        return false;
    }

    username_ = name;
    return true;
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
