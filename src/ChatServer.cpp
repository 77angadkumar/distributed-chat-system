#include "chat/ChatServer.hpp"

#include "chat/ClientSession.hpp"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

#include <spdlog/spdlog.h>

namespace chat {

ChatServer::ChatServer(std::uint16_t port, std::filesystem::path user_storage_path)
    : port_(port),
      user_service_(std::move(user_storage_path)),
      group_service_(nullptr),
      message_service_(nullptr) {
    initialize_platform();
    start_listening();
}

ChatServer::ChatServer(ServerConfig config)
    : config_(std::move(config)),
      database_(std::make_shared<DatabaseManager>(config_.database_connection_string())),
      port_(config_.port),
      user_service_(database_),
      group_service_(database_),
      message_service_(database_) {
    initialize_database();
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
    std::lock_guard lock(clients_mutex_);
    clients_.push_back(client);
}

void ChatServer::remove_client(const std::shared_ptr<ClientSession>& client) {
    const auto username = client->username();
    if (!username.empty()) {
        group_service_.remove_user_from_all_groups(username);
        session_manager_.logout(username);
        user_service_.logout_user(username);
        client->clear_username();
    }

    {
        std::lock_guard lock(clients_mutex_);
        clients_.erase(
            std::remove(clients_.begin(), clients_.end(), client),
            clients_.end()
        );
    }

    if (!username.empty()) {
        broadcast_chat("*** " + username + " left the chat ***\n", client);
    }
}

void ChatServer::broadcast_chat(const std::string& message, const std::shared_ptr<ClientSession>& sender) {
    std::vector<std::shared_ptr<ClientSession>> recipients;
    {
        std::lock_guard lock(clients_mutex_);
        recipients = clients_;
    }

    for (const auto& client : recipients) {
        if (client != sender && client->is_authenticated()) {
            client->send_message(message);
        }
    }
}

std::string ChatServer::register_user(const std::string& username, const std::string& password) {
    std::string error;
    if (!user_service_.register_user(username, password, error)) {
        return error + "\n";
    }

    return "[OK] User registered\n";
}

std::string ChatServer::login_client(
    const std::shared_ptr<ClientSession>& client,
    const std::string& username,
    const std::string& password
) {
    if (client->is_authenticated()) {
        return "[ERROR] Already logged in\n";
    }

    std::string error;
    if (!user_service_.authenticate_user(username, password, error)) {
        return error + "\n";
    }

    if (!session_manager_.login(username, client, error)) {
        return error + "\n";
    }

    if (!user_service_.login_user(username, password, error)) {
        session_manager_.logout(username);
        return error + "\n";
    }

    client->set_username(username);
    broadcast_chat("*** " + username + " joined the chat ***\n", client);
    deliver_queued_messages(username, client);
    return "[OK] Logged in as " + username + "\n";
}

std::string ChatServer::logout_client(const std::shared_ptr<ClientSession>& client) {
    const auto username = client->username();
    if (username.empty()) {
        return "[ERROR] Not logged in\n";
    }

    session_manager_.logout(username);
    user_service_.logout_user(username);
    group_service_.remove_user_from_all_groups(username);
    client->clear_username();
    broadcast_chat("*** " + username + " left the chat ***\n", client);
    return "[OK] Logged out\n";
}

std::string ChatServer::list_online_users() const {
    const auto users = session_manager_.online_users();
    if (users.empty()) {
        return "[USERS] No users online\n";
    }

    std::ostringstream output;
    output << "[USERS]";
    for (const auto& user : users) {
        output << ' ' << user;
    }
    output << '\n';
    return output.str();
}

std::string ChatServer::send_direct_message(
    const std::shared_ptr<ClientSession>& sender,
    const std::string& recipient,
    const std::string& content
) {
    const auto sender_name = sender->username();
    if (sender_name.empty()) {
        return "[ERROR] Login required\n";
    }

    if (recipient.empty() || content.empty()) {
        return "[ERROR] Usage: /msg <username> <message>\n";
    }

    if (!user_service_.user_exists(recipient)) {
        return "[ERROR] User not found\n";
    }

    const Message message{
        sender_name,
        recipient,
        current_timestamp(),
        content
    };

    if (auto recipient_session = session_manager_.find_session(recipient)) {
        std::string error;
        message_service_.save_direct_message(message, true, error);
        recipient_session->send_message(
            "[DM from " + message.sender + " at " + message.timestamp + "] " + message.content + "\n"
        );
        return "[ACK] Message delivered to " + recipient + "\n";
    }

    queue_message(message);
    return "[ACK] User offline. Message queued.\n";
}

void ChatServer::deliver_queued_messages(const std::string& username, const std::shared_ptr<ClientSession>& client) {
    std::string error;
    auto queued_messages = message_service_.load_offline_messages(username, error);

    for (const auto& message : queued_messages) {
        client->send_message(
            "[DM from " + message.sender + " at " + message.timestamp + "] " + message.content + "\n"
        );
    }

    message_service_.mark_delivered(username, error);
}

std::string ChatServer::create_group(const std::shared_ptr<ClientSession>& client, const std::string& group_name) {
    const auto username = client->username();
    if (username.empty()) {
        return "[ERROR] Login required\n";
    }

    std::string error;
    if (!group_service_.create_group(group_name, username, error)) {
        return error + "\n";
    }

    return "[OK] Group created: " + group_name + "\n";
}

std::string ChatServer::join_group(const std::shared_ptr<ClientSession>& client, const std::string& group_name) {
    const auto username = client->username();
    if (username.empty()) {
        return "[ERROR] Login required\n";
    }

    std::string error;
    if (!group_service_.join_group(group_name, username, error)) {
        return error + "\n";
    }

    return "[OK] Joined group: " + group_name + "\n";
}

std::string ChatServer::leave_group(const std::shared_ptr<ClientSession>& client, const std::string& group_name) {
    const auto username = client->username();
    if (username.empty()) {
        return "[ERROR] Login required\n";
    }

    std::string error;
    if (!group_service_.leave_group(group_name, username, error)) {
        return error + "\n";
    }

    return "[OK] Left group: " + group_name + "\n";
}

std::string ChatServer::list_groups() const {
    const auto groups = group_service_.list_groups();
    if (groups.empty()) {
        return "[GROUPS] No groups\n";
    }

    std::ostringstream output;
    output << "[GROUPS]";
    for (const auto& group : groups) {
        output << ' ' << group;
    }
    output << '\n';
    return output.str();
}

std::string ChatServer::group_members(const std::string& group_name) const {
    std::string error;
    const auto members = group_service_.group_members(group_name, error);
    if (!error.empty()) {
        return error + "\n";
    }

    std::ostringstream output;
    output << "[GROUP " << group_name << " MEMBERS]";
    for (const auto& member : members) {
        output << ' ' << member;
    }
    output << '\n';
    return output.str();
}

std::string ChatServer::delete_group(const std::shared_ptr<ClientSession>& client, const std::string& group_name) {
    const auto username = client->username();
    if (username.empty()) {
        return "[ERROR] Login required\n";
    }

    std::string error;
    if (!group_service_.delete_group(group_name, username, error)) {
        return error + "\n";
    }

    return "[OK] Group deleted: " + group_name + "\n";
}

std::string ChatServer::send_group_message(
    const std::shared_ptr<ClientSession>& sender,
    const std::string& group_name,
    const std::string& content
) {
    const auto sender_name = sender->username();
    if (sender_name.empty()) {
        return "[ERROR] Login required\n";
    }

    if (group_name.empty() || content.empty()) {
        return "[ERROR] Invalid command syntax\n";
    }

    std::string error;
    const auto recipients = group_service_.broadcast_recipients(group_name, sender_name, error);
    if (!error.empty()) {
        return error + "\n";
    }

    std::size_t delivered = 0;
    const auto timestamp = current_timestamp();
    const Message message{sender_name, group_name, timestamp, content};
    const auto payload = "[GROUP " + group_name + " from " + sender_name + " at " + timestamp + "] " + content + "\n";

    for (const auto& recipient : recipients) {
        if (auto session = session_manager_.find_session(recipient)) {
            session->send_message(payload);
            ++delivered;
        }
    }

    std::string save_error;
    message_service_.save_group_message(group_name, message, delivered > 0, save_error);
    return "[ACK] Message sent to group " + group_name + " (" + std::to_string(delivered) + " members)\n";
}

std::string ChatServer::history(const std::shared_ptr<ClientSession>& client, std::size_t limit) const {
    const auto username = client->username();
    if (username.empty()) {
        return "[ERROR] Login required\n";
    }

    std::string error;
    const auto messages = message_service_.history(username, limit, error);
    if (!error.empty()) {
        return "[ERROR] Database unavailable\n";
    }
    return format_messages(messages);
}

std::string ChatServer::history_with_user(const std::shared_ptr<ClientSession>& client, const std::string& username, std::size_t limit) const {
    const auto current_user = client->username();
    if (current_user.empty()) {
        return "[ERROR] Login required\n";
    }

    std::string error;
    const auto messages = message_service_.history_with_user(current_user, username, limit, error);
    if (!error.empty()) {
        return "[ERROR] Database unavailable\n";
    }
    return format_messages(messages);
}

std::string ChatServer::group_history(const std::string& group_name, std::size_t limit) const {
    std::string error;
    const auto messages = message_service_.group_history(group_name, limit, error);
    if (!error.empty()) {
        return "[ERROR] Database unavailable\n";
    }
    return format_messages(messages);
}

void ChatServer::initialize_database() {
    std::string error;
    if (!database_->connect(error)) {
        spdlog::warn("PostgreSQL unavailable; server will continue with in-memory fallback: {}", error);
        return;
    }

    std::ifstream schema("database/schema.sql");
    if (!schema) {
        spdlog::warn("database/schema.sql not found; skipping schema initialization");
        return;
    }

    std::ostringstream schema_sql;
    schema_sql << schema.rdbuf();
    if (!database_->initialize_schema(schema_sql.str(), error)) {
        spdlog::error("Failed to initialize schema: {}", error);
        return;
    }

    group_service_.load_from_database();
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
        register_client(client);
        client_threads_.emplace_back([client] {
            client->run();
        });
    }
}

void ChatServer::queue_message(const Message& message) {
    std::string error;
    message_service_.save_direct_message(message, false, error);
}

std::string ChatServer::format_messages(const std::vector<Message>& messages) {
    if (messages.empty()) {
        return "[HISTORY] No messages\n";
    }

    std::ostringstream output;
    output << "[HISTORY]\n";
    for (const auto& message : messages) {
        output << '[' << message.timestamp << "] " << message.sender;
        if (!message.recipient.empty()) {
            output << " -> " << message.recipient;
        }
        output << ": " << message.content << '\n';
    }
    return output.str();
}

std::string ChatServer::current_timestamp() {
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);

    std::tm local_time{};
#ifdef _WIN32
    localtime_s(&local_time, &time);
#else
    localtime_r(&time, &local_time);
#endif

    std::ostringstream output;
    output << std::put_time(&local_time, "%Y-%m-%d %H:%M:%S");
    return output.str();
}

}
