#pragma once

#include "chat/Socket.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace chat {

class ClientSession;

class ChatServer {
public:
    explicit ChatServer(std::uint16_t port);
    ~ChatServer();

    ChatServer(const ChatServer&) = delete;
    ChatServer& operator=(const ChatServer&) = delete;

    void run();
    void stop();

    void register_client(const std::shared_ptr<ClientSession>& client);
    void remove_client(const std::shared_ptr<ClientSession>& client);
    void broadcast(const std::string& message, const std::shared_ptr<ClientSession>& sender);

private:
    void initialize_platform();
    void cleanup_platform();
    void start_listening();
    void accept_loop();

    std::uint16_t port_;
    SocketHandle listen_socket_ = invalid_socket;
    std::atomic_bool running_{false};
    std::mutex clients_mutex_;
    std::vector<std::shared_ptr<ClientSession>> clients_;
    std::vector<std::thread> client_threads_;
};

}
