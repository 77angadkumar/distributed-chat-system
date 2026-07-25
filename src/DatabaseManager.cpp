#include "chat/DatabaseManager.hpp"

#include <spdlog/spdlog.h>

#include <algorithm>
#include <sstream>
#include <utility>

namespace chat {
namespace {

constexpr auto kUserIdSql = "SELECT id FROM users WHERE username = $1";
constexpr auto kGroupIdSql = "SELECT id FROM groups WHERE name = $1";

std::string bool_param(bool value) {
    return value ? "true" : "false";
}

}

DatabaseManager::DatabaseManager(std::string connection_string)
    : connection_string_(std::move(connection_string)) {}

DatabaseManager::~DatabaseManager() {
    disconnect();
}

bool DatabaseManager::connect(std::string& error) {
    std::lock_guard lock(mutex_);
    disconnect();

    connection_ = PQconnectdb(connection_string_.c_str());
    if (PQstatus(connection_) != CONNECTION_OK) {
        error = PQerrorMessage(connection_);
        spdlog::error("Database connection failed: {}", error);
        disconnect();
        return false;
    }

    spdlog::info("Connected to PostgreSQL");
    return true;
}

void DatabaseManager::disconnect() {
    if (connection_ != nullptr) {
        PQfinish(connection_);
        connection_ = nullptr;
    }
}

bool DatabaseManager::is_connected() const {
    std::lock_guard lock(mutex_);
    return connection_ != nullptr && PQstatus(connection_) == CONNECTION_OK;
}

bool DatabaseManager::execute(const std::string& sql, const std::vector<std::string>& params, std::string& error) {
    std::lock_guard lock(mutex_);
    if (connection_ == nullptr) {
        error = "Database is not connected";
        return false;
    }

    const auto values = parameter_values(params);
    PGresult* result = PQexecParams(
        connection_,
        sql.c_str(),
        static_cast<int>(params.size()),
        nullptr,
        values.data(),
        nullptr,
        nullptr,
        0
    );

    const auto status = PQresultStatus(result);
    if (!status_is_success(status)) {
        error = result_error(connection_, result);
        spdlog::error("Database execute failed: {}", error);
        PQclear(result);
        return false;
    }

    PQclear(result);
    return true;
}

QueryResult DatabaseManager::query(const std::string& sql, const std::vector<std::string>& params, std::string& error) const {
    std::lock_guard lock(mutex_);
    QueryResult output;
    if (connection_ == nullptr) {
        error = "Database is not connected";
        return output;
    }

    const auto values = parameter_values(params);
    PGresult* result = PQexecParams(
        connection_,
        sql.c_str(),
        static_cast<int>(params.size()),
        nullptr,
        values.data(),
        nullptr,
        nullptr,
        0
    );

    const auto status = PQresultStatus(result);
    if (status != PGRES_TUPLES_OK && status != PGRES_COMMAND_OK) {
        error = result_error(connection_, result);
        spdlog::error("Database query failed: {}", error);
        PQclear(result);
        return output;
    }

    const int rows = PQntuples(result);
    const int columns = PQnfields(result);
    output.rows.reserve(static_cast<std::size_t>(rows));
    for (int row = 0; row < rows; ++row) {
        std::vector<std::string> values_for_row;
        values_for_row.reserve(static_cast<std::size_t>(columns));
        for (int column = 0; column < columns; ++column) {
            values_for_row.emplace_back(PQgetisnull(result, row, column) ? "" : PQgetvalue(result, row, column));
        }
        output.rows.push_back(std::move(values_for_row));
    }

    PQclear(result);
    return output;
}

bool DatabaseManager::prepare(const std::string& name, const std::string& sql, int parameter_count, std::string& error) {
    std::lock_guard lock(mutex_);
    if (connection_ == nullptr) {
        error = "Database is not connected";
        return false;
    }

    PGresult* result = PQprepare(connection_, name.c_str(), sql.c_str(), parameter_count, nullptr);
    if (PQresultStatus(result) != PGRES_COMMAND_OK) {
        error = result_error(connection_, result);
        spdlog::error("Database prepare failed: {}", error);
        PQclear(result);
        return false;
    }

    PQclear(result);
    return true;
}

bool DatabaseManager::beginTransaction(std::string& error) {
    return execute("BEGIN", {}, error);
}

bool DatabaseManager::commit(std::string& error) {
    return execute("COMMIT", {}, error);
}

bool DatabaseManager::rollback(std::string& error) {
    return execute("ROLLBACK", {}, error);
}

bool DatabaseManager::initialize_schema(const std::string& schema_sql, std::string& error) {
    std::lock_guard lock(mutex_);
    if (connection_ == nullptr) {
        error = "Database is not connected";
        return false;
    }

    PGresult* result = PQexec(connection_, schema_sql.c_str());
    if (PQresultStatus(result) != PGRES_COMMAND_OK) {
        error = result_error(connection_, result);
        spdlog::error("Schema initialization failed: {}", error);
        PQclear(result);
        return false;
    }

    PQclear(result);
    return true;
}

bool DatabaseManager::createUser(const std::string& username, const std::string& password_hash, std::string& error) {
    return execute(
        "INSERT INTO users (username, password_hash) VALUES ($1, $2)",
        {username, password_hash},
        error
    );
}

std::optional<std::string> DatabaseManager::password_hash_for_user(const std::string& username, std::string& error) const {
    const auto result = query("SELECT password_hash FROM users WHERE username = $1", {username}, error);
    if (!error.empty() || result.rows.empty()) {
        return std::nullopt;
    }
    return result.rows.front().front();
}

bool DatabaseManager::authenticate(const std::string& username, const std::string& password_hash, std::string& error) const {
    const auto result = query(
        "SELECT 1 FROM users WHERE username = $1 AND password_hash = $2",
        {username, password_hash},
        error
    );
    return error.empty() && !result.rows.empty();
}

bool DatabaseManager::user_exists(const std::string& username, std::string& error) const {
    const auto result = query("SELECT 1 FROM users WHERE username = $1", {username}, error);
    return error.empty() && !result.rows.empty();
}

bool DatabaseManager::updateLastSeen(const std::string& username, std::string& error) {
    return execute("UPDATE users SET last_seen = NOW() WHERE username = $1", {username}, error);
}

bool DatabaseManager::setOnlineStatus(const std::string& username, bool online, std::string& error) {
    if (online) {
        return execute(
            "INSERT INTO user_sessions (user_id, online_status) "
            "SELECT id, TRUE FROM users WHERE username = $1 "
            "ON CONFLICT DO NOTHING",
            {username},
            error
        );
    }

    return execute(
        "UPDATE user_sessions SET online_status = FALSE, logout_time = NOW() "
        "WHERE user_id = (SELECT id FROM users WHERE username = $1) AND online_status = TRUE",
        {username},
        error
    ) && updateLastSeen(username, error);
}

bool DatabaseManager::saveMessage(
    const std::string& sender,
    const std::optional<std::string>& receiver,
    const std::optional<std::string>& group_name,
    const std::string& message,
    bool delivered,
    std::string& error
) {
    if (receiver.has_value()) {
        return execute(
            "INSERT INTO messages (sender_id, receiver_id, message, delivered) "
            "VALUES ((SELECT id FROM users WHERE username = $1), (SELECT id FROM users WHERE username = $2), $3, $4)",
            {sender, *receiver, message, bool_param(delivered)},
            error
        );
    }

    return execute(
        "INSERT INTO messages (sender_id, group_id, message, delivered) "
        "VALUES ((SELECT id FROM users WHERE username = $1), (SELECT id FROM groups WHERE name = $2), $3, $4)",
        {sender, group_name.value_or(""), message, bool_param(delivered)},
        error
    );
}

std::vector<Message> DatabaseManager::loadMessages(const std::string& username, std::size_t limit, std::string& error) const {
    const auto result = query(
        "SELECT sender.username, COALESCE(receiver.username, ''), to_char(messages.timestamp, 'YYYY-MM-DD HH24:MI:SS'), messages.message "
        "FROM messages "
        "JOIN users sender ON sender.id = messages.sender_id "
        "LEFT JOIN users receiver ON receiver.id = messages.receiver_id "
        "WHERE messages.sender_id = (SELECT id FROM users WHERE username = $1) "
        "   OR messages.receiver_id = (SELECT id FROM users WHERE username = $1) "
        "ORDER BY messages.timestamp DESC LIMIT $2",
        {username, std::to_string(limit)},
        error
    );

    std::vector<Message> messages;
    for (const auto& row : result.rows) {
        messages.push_back({row[0], row[1], row[2], row[3]});
    }
    std::reverse(messages.begin(), messages.end());
    return messages;
}

std::vector<Message> DatabaseManager::loadMessagesBetween(const std::string& first_user, const std::string& second_user, std::size_t limit, std::string& error) const {
    const auto result = query(
        "SELECT sender.username, receiver.username, to_char(messages.timestamp, 'YYYY-MM-DD HH24:MI:SS'), messages.message "
        "FROM messages "
        "JOIN users sender ON sender.id = messages.sender_id "
        "JOIN users receiver ON receiver.id = messages.receiver_id "
        "WHERE ((sender.username = $1 AND receiver.username = $2) OR (sender.username = $2 AND receiver.username = $1)) "
        "ORDER BY messages.timestamp DESC LIMIT $3",
        {first_user, second_user, std::to_string(limit)},
        error
    );

    std::vector<Message> messages;
    for (const auto& row : result.rows) {
        messages.push_back({row[0], row[1], row[2], row[3]});
    }
    std::reverse(messages.begin(), messages.end());
    return messages;
}

std::vector<Message> DatabaseManager::loadGroupMessages(const std::string& group_name, std::size_t limit, std::string& error) const {
    const auto result = query(
        "SELECT sender.username, groups.name, to_char(messages.timestamp, 'YYYY-MM-DD HH24:MI:SS'), messages.message "
        "FROM messages "
        "JOIN users sender ON sender.id = messages.sender_id "
        "JOIN groups ON groups.id = messages.group_id "
        "WHERE groups.name = $1 "
        "ORDER BY messages.timestamp DESC LIMIT $2",
        {group_name, std::to_string(limit)},
        error
    );

    std::vector<Message> messages;
    for (const auto& row : result.rows) {
        messages.push_back({row[0], row[1], row[2], row[3]});
    }
    std::reverse(messages.begin(), messages.end());
    return messages;
}

std::vector<Message> DatabaseManager::loadUndeliveredMessages(const std::string& username, std::string& error) const {
    const auto result = query(
        "SELECT sender.username, receiver.username, to_char(messages.timestamp, 'YYYY-MM-DD HH24:MI:SS'), messages.message "
        "FROM messages "
        "JOIN users sender ON sender.id = messages.sender_id "
        "JOIN users receiver ON receiver.id = messages.receiver_id "
        "WHERE receiver.username = $1 AND messages.delivered = FALSE "
        "ORDER BY messages.timestamp ASC",
        {username},
        error
    );

    std::vector<Message> messages;
    for (const auto& row : result.rows) {
        messages.push_back({row[0], row[1], row[2], row[3]});
    }
    return messages;
}

bool DatabaseManager::markMessagesDelivered(const std::string& username, std::string& error) {
    return execute(
        "UPDATE messages SET delivered = TRUE "
        "WHERE receiver_id = (SELECT id FROM users WHERE username = $1) AND delivered = FALSE",
        {username},
        error
    );
}

bool DatabaseManager::createGroup(const std::string& group_name, const std::string& owner, std::string& error) {
    DatabaseTransaction transaction(*this);
    if (!transaction.begin(error)) {
        return false;
    }

    if (!execute(
        "INSERT INTO groups (name, owner_id) VALUES ($1, (SELECT id FROM users WHERE username = $2))",
        {group_name, owner},
        error
    )) {
        return false;
    }

    if (!joinGroup(group_name, owner, error)) {
        return false;
    }

    return transaction.commit(error);
}

bool DatabaseManager::deleteGroup(const std::string& group_name, std::string& error) {
    return execute("DELETE FROM groups WHERE name = $1", {group_name}, error);
}

bool DatabaseManager::joinGroup(const std::string& group_name, const std::string& username, std::string& error) {
    return execute(
        "INSERT INTO group_members (group_id, user_id) "
        "VALUES ((SELECT id FROM groups WHERE name = $1), (SELECT id FROM users WHERE username = $2)) "
        "ON CONFLICT DO NOTHING",
        {group_name, username},
        error
    );
}

bool DatabaseManager::leaveGroup(const std::string& group_name, const std::string& username, std::string& error) {
    return execute(
        "DELETE FROM group_members "
        "WHERE group_id = (SELECT id FROM groups WHERE name = $1) "
        "AND user_id = (SELECT id FROM users WHERE username = $2)",
        {group_name, username},
        error
    );
}

std::optional<std::string> DatabaseManager::groupOwner(const std::string& group_name, std::string& error) const {
    const auto result = query(
        "SELECT users.username FROM groups JOIN users ON users.id = groups.owner_id WHERE groups.name = $1",
        {group_name},
        error
    );
    if (!error.empty() || result.rows.empty()) {
        return std::nullopt;
    }
    return result.rows.front().front();
}

std::vector<std::string> DatabaseManager::loadGroups(std::string& error) const {
    const auto result = query("SELECT name FROM groups ORDER BY name ASC", {}, error);
    std::vector<std::string> groups;
    for (const auto& row : result.rows) {
        groups.push_back(row[0]);
    }
    return groups;
}

std::vector<std::string> DatabaseManager::loadGroupMembers(const std::string& group_name, std::string& error) const {
    const auto result = query(
        "SELECT users.username FROM group_members "
        "JOIN users ON users.id = group_members.user_id "
        "JOIN groups ON groups.id = group_members.group_id "
        "WHERE groups.name = $1 ORDER BY users.username ASC",
        {group_name},
        error
    );
    std::vector<std::string> members;
    for (const auto& row : result.rows) {
        members.push_back(row[0]);
    }
    return members;
}

std::vector<std::string> DatabaseManager::loadJoinedGroups(const std::string& username, std::string& error) const {
    const auto result = query(
        "SELECT groups.name FROM group_members "
        "JOIN groups ON groups.id = group_members.group_id "
        "JOIN users ON users.id = group_members.user_id "
        "WHERE users.username = $1 ORDER BY groups.name ASC",
        {username},
        error
    );
    std::vector<std::string> groups;
    for (const auto& row : result.rows) {
        groups.push_back(row[0]);
    }
    return groups;
}

std::string DatabaseManager::execute_scalar_id_query(const std::string& sql, const std::vector<std::string>& params, std::string& error) const {
    const auto result = query(sql, params, error);
    if (!error.empty() || result.rows.empty() || result.rows.front().empty()) {
        return {};
    }
    return result.rows.front().front();
}

std::vector<const char*> DatabaseManager::parameter_values(const std::vector<std::string>& params) {
    std::vector<const char*> values;
    values.reserve(params.size());
    for (const auto& param : params) {
        values.push_back(param.c_str());
    }
    return values;
}

std::string DatabaseManager::result_error(PGconn* connection, PGresult* result) {
    if (result != nullptr && PQresultErrorMessage(result) != nullptr && *PQresultErrorMessage(result) != '\0') {
        return PQresultErrorMessage(result);
    }
    return connection != nullptr ? PQerrorMessage(connection) : "Unknown database error";
}

bool DatabaseManager::status_is_success(ExecStatusType status) {
    return status == PGRES_COMMAND_OK || status == PGRES_TUPLES_OK;
}

DatabaseTransaction::DatabaseTransaction(DatabaseManager& database) : database_(database) {}

DatabaseTransaction::~DatabaseTransaction() {
    rollback_if_needed();
}

bool DatabaseTransaction::begin(std::string& error) {
    active_ = database_.beginTransaction(error);
    return active_;
}

bool DatabaseTransaction::commit(std::string& error) {
    if (!active_) {
        return true;
    }
    if (!database_.commit(error)) {
        return false;
    }
    active_ = false;
    return true;
}

void DatabaseTransaction::rollback_if_needed() {
    if (active_) {
        std::string error;
        database_.rollback(error);
        active_ = false;
    }
}

}
