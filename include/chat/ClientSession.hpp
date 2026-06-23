#pragma once

#include "chat/Socket.hpp"

#include <memory>
#include <mutex>
#include <string>

namespace chat {

class ChatServer;

class ClientSession : public std::enable_shared_from_this<ClientSession> {
public:
    ClientSession(SocketHandle socket, ChatServer& server);
    ~ClientSession();

    ClientSession(const ClientSession&) = delete;
    ClientSession& operator=(const ClientSession&) = delete;

    void run();
    void send_message(const std::string& message);
    void disconnect();
    const std::string& username() const;

private:
    bool login();
    bool receive_line(std::string& line);
    bool send_all(const std::string& message);
    SocketHandle socket_ = invalid_socket;
    ChatServer& server_;
    std::string username_;
    std::mutex send_mutex_;
};

}
