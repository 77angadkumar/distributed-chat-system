#pragma once

#include "chat/Socket.hpp"

#include <functional>
#include <memory>
#include <mutex>
#include <string>

namespace chat {

class ChatServer;

class ClientSession : public std::enable_shared_from_this<ClientSession> {
public:
    using MessageWriter = std::function<void(const std::string&)>;

    ClientSession(SocketHandle socket, ChatServer& server);
    ClientSession(ChatServer& server, MessageWriter writer);
    ~ClientSession();

    ClientSession(const ClientSession&) = delete;
    ClientSession& operator=(const ClientSession&) = delete;

    void run();
    void send_message(const std::string& message);
    void disconnect();
    std::string username() const;
    bool is_authenticated() const;
    void set_username(std::string username);
    void clear_username();

private:
    void handle_line(const std::string& line);
    void handle_command(const std::string& line);
    bool receive_line(std::string& line);
    bool send_all(const std::string& message);

    SocketHandle socket_ = invalid_socket;
    ChatServer& server_;
    std::string username_;
    std::mutex send_mutex_;
    mutable std::mutex state_mutex_;
    MessageWriter writer_;
};

}
