#pragma once

#include "chat/Socket.hpp"
#include "chat/DatabaseManager.hpp"
#include "chat/GroupService.hpp"
#include "chat/Message.hpp"
#include "chat/MessageService.hpp"
#include "chat/ServerConfig.hpp"
#include "chat/SessionManager.hpp"
#include "chat/UserService.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace chat {

class ClientSession;

class ChatServer {
public:
    explicit ChatServer(std::uint16_t port, std::filesystem::path user_storage_path = "data/users.json");
    explicit ChatServer(ServerConfig config);
    ~ChatServer();

    ChatServer(const ChatServer&) = delete;
    ChatServer& operator=(const ChatServer&) = delete;

    void run();
    void stop();

    void register_client(const std::shared_ptr<ClientSession>& client);
    void remove_client(const std::shared_ptr<ClientSession>& client);
    void broadcast_chat(const std::string& message, const std::shared_ptr<ClientSession>& sender);

    std::string register_user(const std::string& username, const std::string& password);
    std::string login_client(const std::shared_ptr<ClientSession>& client, const std::string& username, const std::string& password);
    std::string logout_client(const std::shared_ptr<ClientSession>& client);
    std::string list_online_users() const;
    std::string send_direct_message(const std::shared_ptr<ClientSession>& sender, const std::string& recipient, const std::string& content);
    void deliver_queued_messages(const std::string& username, const std::shared_ptr<ClientSession>& client);

    std::string create_group(const std::shared_ptr<ClientSession>& client, const std::string& group_name);
    std::string join_group(const std::shared_ptr<ClientSession>& client, const std::string& group_name);
    std::string leave_group(const std::shared_ptr<ClientSession>& client, const std::string& group_name);
    std::string list_groups() const;
    std::string group_members(const std::string& group_name) const;
    std::string delete_group(const std::shared_ptr<ClientSession>& client, const std::string& group_name);
    std::string send_group_message(const std::shared_ptr<ClientSession>& sender, const std::string& group_name, const std::string& content);
    std::string history(const std::shared_ptr<ClientSession>& client, std::size_t limit = 50) const;
    std::string history_with_user(const std::shared_ptr<ClientSession>& client, const std::string& username, std::size_t limit = 50) const;
    std::string group_history(const std::string& group_name, std::size_t limit = 50) const;

private:
    void initialize_database();
    void initialize_platform();
    void cleanup_platform();
    void start_listening();
    void accept_loop();
    void queue_message(const Message& message);
    static std::string format_messages(const std::vector<Message>& messages);
    static std::string current_timestamp();

    ServerConfig config_;
    std::shared_ptr<DatabaseManager> database_;
    std::uint16_t port_;
    SocketHandle listen_socket_ = invalid_socket;
    std::atomic_bool running_{false};
    std::mutex clients_mutex_;
    std::vector<std::shared_ptr<ClientSession>> clients_;
    std::vector<std::thread> client_threads_;
    UserService user_service_;
    SessionManager session_manager_;
    GroupService group_service_;
    MessageService message_service_;
};

}
