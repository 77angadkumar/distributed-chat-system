#include "chat/ChatServer.hpp"

#include "chat/ClientSession.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace chat {

ChatServer::ChatServer(std::uint16_t port) : port_(port) {
    initialize_platform();
    start_listening();
}

ChatServer::~ChatServer() {
    stop();
    cleanup_platform();
}

void ChatServer::run() {
    running_ = true;
    std::cout << "Chat server listening on port " << port_ << '\n';
    accept_loop();
}

void ChatServer::stop() {
    running_ = false;

    if (listen_socket_ != invalid_socket) {
        close_socket(listen_socket_);
        listen_socket_ = invalid_socket;
    }

    std::vector<std::shared_ptr<ClientSession>> clients;
    {
        std::lock_guard lock(clients_mutex_);
        clients = clients_;
    }

    for (const auto& client : clients) {
        client->disconnect();
    }

    for (auto& thread : client_threads_) {
        if (thread.joinable()) {
            thread.join();
        }
    }
}

void ChatServer::register_client(const std::shared_ptr<ClientSession>& client) {
    {
        std::lock_guard lock(clients_mutex_);
        clients_.push_back(client);
    }

    broadcast("*** " + client->username() + " joined the chat ***\n", client);
}

void ChatServer::remove_client(const std::shared_ptr<ClientSession>& client) {
    {
        std::lock_guard lock(clients_mutex_);
        clients_.erase(
            std::remove(clients_.begin(), clients_.end(), client),
            clients_.end()
        );
    }

    if (!client->username().empty()) {
        broadcast("*** " + client->username() + " left the chat ***\n", client);
    }
}

void ChatServer::broadcast(const std::string& message, const std::shared_ptr<ClientSession>& sender) {
    std::vector<std::shared_ptr<ClientSession>> recipients;
    {
        std::lock_guard lock(clients_mutex_);
        recipients = clients_;
    }

    for (const auto& client : recipients) {
        if (client != sender) {
            client->send_message(message);
        }
    }
}

void ChatServer::initialize_platform() {
#ifdef _WIN32
    WSADATA data{};
    const int result = WSAStartup(MAKEWORD(2, 2), &data);
    if (result != 0) {
        throw std::runtime_error("WSAStartup failed");
    }
#endif
}

void ChatServer::cleanup_platform() {
#ifdef _WIN32
    WSACleanup();
#endif
}

void ChatServer::start_listening() {
    listen_socket_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listen_socket_ == invalid_socket) {
        throw std::runtime_error("Failed to create socket");
    }

    int reuse = 1;
    setsockopt(
        listen_socket_,
        SOL_SOCKET,
        SO_REUSEADDR,
        reinterpret_cast<const char*>(&reuse),
        sizeof(reuse)
    );

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port_);

    if (::bind(listen_socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        close_socket(listen_socket_);
        listen_socket_ = invalid_socket;
        throw std::runtime_error("Failed to bind socket");
    }

    if (::listen(listen_socket_, SOMAXCONN) < 0) {
        close_socket(listen_socket_);
        listen_socket_ = invalid_socket;
        throw std::runtime_error("Failed to listen on socket");
    }
}

void ChatServer::accept_loop() {
    while (running_) {
        sockaddr_in client_address{};
#ifdef _WIN32
        int address_length = sizeof(client_address);
#else
        socklen_t address_length = sizeof(client_address);
#endif

        SocketHandle client_socket = ::accept(
            listen_socket_,
            reinterpret_cast<sockaddr*>(&client_address),
            &address_length
        );

        if (client_socket == invalid_socket) {
            if (running_) {
                std::cerr << "Failed to accept client\n";
            }
            continue;
        }

        auto client = std::make_shared<ClientSession>(client_socket, *this);
        client_threads_.emplace_back([client] {
            client->run();
        });
    }
}

}
