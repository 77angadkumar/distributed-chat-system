# C++20 TCP Chat Server - Phase 3

Phase 3 extends the multi-threaded TCP chat server with authentication, direct messaging, offline delivery, and group chat.

## Features

- Accepts multiple TCP clients
- Uses one thread per connected client
- Supports `/register`, `/login`, `/logout`, and `/users`
- Stores salted password hashes in `data/users.json`
- Prevents duplicate logins
- Broadcasts normal chat messages from authenticated users
- Supports direct messages with `/msg <username> <message>`
- Queues direct messages for offline users and delivers them after login
- Supports group creation, membership, ownership, and group messaging
- Removes users from groups on logout and deletes empty groups
- Uses a clean `include/` and `src/` project layout
- Builds with CMake and C++20 on Windows and Linux

## Architecture Overview

- `ChatServer` owns the listening socket, client thread lifecycle, connected client list, direct-message routing, and offline message queue.
- `ClientSession` owns one client connection, parses commands, sends responses, and protects socket writes with a mutex.
- `UserService` owns user credentials, salted password hashing, JSON persistence, and online/offline status.
- `SessionManager` owns the active username-to-session map and prevents duplicate logins.
- `GroupService` owns group creation, ownership, membership indexes, membership cleanup, and broadcast recipient snapshots.
- `Group` stores one group's owner, members, name, and creation timestamp.
- `Message` is the value type used for direct and queued offline messages.
- `Socket.hpp` isolates the small Windows/Linux socket API differences.

Shared state is protected with RAII locks. `UserService`, `SessionManager`, and `GroupService` use `std::shared_mutex` for read-heavy access, while connected clients and offline message queues use ordinary mutexes.

## Commands

Authentication and direct messaging:

```text
/register <username> <password>
/login <username> <password>
/logout
/users
/msg <username> <message>
```

Group chat:

```text
/create-group <group_name>
/join <group_name>
/leave <group_name>
/groups
/group-members <group_name>
/delete-group <group_name>
/groupmsg <group_name> <message>
```

After login, any line that does not start with `/` is broadcast to other authenticated users.

Typical responses:

```text
[OK] User registered
[OK] Logged in as alice
[ACK] Message delivered to bob
[ACK] User offline. Message queued.
[ERROR] Invalid credentials
[ERROR] User already exists
[ERROR] User not found
[ERROR] User already online
[ERROR] Usage: /msg <username> <message>
[ERROR] Group already exists
[ERROR] Group not found
[ERROR] Not a member of this group
[ERROR] Permission denied
[ERROR] Invalid command syntax
```

## Group Design

Groups are in-memory for Phase 3. `GroupService` maintains two indexes:

```text
group name -> Group
username   -> joined group names
```

The creator becomes the group owner. Only the owner can delete the group. If an owner leaves while members remain, ownership transfers deterministically to the first sorted remaining member. Empty groups are deleted automatically.

Group messages are routed by `ChatServer`: `GroupService` returns a recipient snapshot, then `ChatServer` looks up online sessions and sends only to connected members. Offline members are ignored.

## Thread Safety

- `GroupService` protects both group indexes with one `std::shared_mutex`, avoiding cross-lock deadlocks.
- Mutating group operations use exclusive locks.
- Listing groups, listing members, membership checks, and recipient lookup use shared locks.
- Socket writes happen after group locks are released.
- `ClientSession` serializes writes to each client socket.

## Group Message Sequence

```mermaid
sequenceDiagram
    participant Client as Sender Client
    participant Session as ClientSession
    participant Server as ChatServer
    participant Groups as GroupService
    participant Sessions as SessionManager
    participant Member as Online Group Member

    Client->>Session: /groupmsg cpp_team Hello
    Session->>Server: send_group_message(sender, group, content)
    Server->>Groups: broadcast_recipients(group, sender)
    Groups-->>Server: member snapshot excluding sender
    loop each recipient
        Server->>Sessions: find_session(recipient)
        Sessions-->>Server: active session or null
        Server->>Member: [GROUP cpp_team from sender at time] Hello
    end
    Server-->>Session: [ACK] Message sent to group cpp_team (N members)
    Session-->>Client: ACK
```

## Build

```sh
cmake -S . -B build
cmake --build build
```

The build uses `nlohmann/json` for persistence and GoogleTest for tests. CMake first tries installed packages and fetches them when needed.

## Run

```sh
./build/chat_server 5000
```

On Windows, the executable may be under the selected build configuration:

```sh
.\build\Debug\chat_server.exe 5000
```

## Test Manually

Open two or more terminals and connect with Telnet, Netcat, or another TCP client:

```sh
nc localhost 5000
```

Register and log in from each client, then type messages.

## Run Automated Tests

```sh
ctest --test-dir build -C Debug --output-on-failure
```

On single-configuration generators, omit `-C Debug`.
