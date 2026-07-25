#pragma once

#include "chat/Message.hpp"

#include <libpq-fe.h>

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace chat {

class DatabaseTransaction;

struct QueryResult {
    std::vector<std::vector<std::string>> rows;
};

class DatabaseManager {
public:
    explicit DatabaseManager(std::string connection_string);
    ~DatabaseManager();

    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    bool connect(std::string& error);
    void disconnect();
    [[nodiscard]] bool is_connected() const;

    bool execute(const std::string& sql, const std::vector<std::string>& params, std::string& error);
    QueryResult query(const std::string& sql, const std::vector<std::string>& params, std::string& error) const;
    bool prepare(const std::string& name, const std::string& sql, int parameter_count, std::string& error);

    bool beginTransaction(std::string& error);
    bool commit(std::string& error);
    bool rollback(std::string& error);

    bool initialize_schema(const std::string& schema_sql, std::string& error);

    bool createUser(const std::string& username, const std::string& password_hash, std::string& error);
    std::optional<std::string> password_hash_for_user(const std::string& username, std::string& error) const;
    bool authenticate(const std::string& username, const std::string& password_hash, std::string& error) const;
    bool user_exists(const std::string& username, std::string& error) const;
    bool updateLastSeen(const std::string& username, std::string& error);
    bool setOnlineStatus(const std::string& username, bool online, std::string& error);

    bool saveMessage(
        const std::string& sender,
        const std::optional<std::string>& receiver,
        const std::optional<std::string>& group_name,
        const std::string& message,
        bool delivered,
        std::string& error
    );
    std::vector<Message> loadMessages(const std::string& username, std::size_t limit, std::string& error) const;
    std::vector<Message> loadMessagesBetween(const std::string& first_user, const std::string& second_user, std::size_t limit, std::string& error) const;
    std::vector<Message> loadGroupMessages(const std::string& group_name, std::size_t limit, std::string& error) const;
    std::vector<Message> loadUndeliveredMessages(const std::string& username, std::string& error) const;
    bool markMessagesDelivered(const std::string& username, std::string& error);

    bool createGroup(const std::string& group_name, const std::string& owner, std::string& error);
    bool deleteGroup(const std::string& group_name, std::string& error);
    bool joinGroup(const std::string& group_name, const std::string& username, std::string& error);
    bool leaveGroup(const std::string& group_name, const std::string& username, std::string& error);
    std::optional<std::string> groupOwner(const std::string& group_name, std::string& error) const;
    std::vector<std::string> loadGroups(std::string& error) const;
    std::vector<std::string> loadGroupMembers(const std::string& group_name, std::string& error) const;
    std::vector<std::string> loadJoinedGroups(const std::string& username, std::string& error) const;

private:
    std::string execute_scalar_id_query(const std::string& sql, const std::vector<std::string>& params, std::string& error) const;
    static std::vector<const char*> parameter_values(const std::vector<std::string>& params);
    static std::string result_error(PGconn* connection, PGresult* result);
    static bool status_is_success(ExecStatusType status);

    std::string connection_string_;
    mutable std::mutex mutex_;
    PGconn* connection_ = nullptr;
};

class DatabaseTransaction {
public:
    explicit DatabaseTransaction(DatabaseManager& database);
    ~DatabaseTransaction();

    DatabaseTransaction(const DatabaseTransaction&) = delete;
    DatabaseTransaction& operator=(const DatabaseTransaction&) = delete;

    bool begin(std::string& error);
    bool commit(std::string& error);
    void rollback_if_needed();

private:
    DatabaseManager& database_;
    bool active_ = false;
};

}
