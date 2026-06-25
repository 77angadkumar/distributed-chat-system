# C++20 TCP Chat Server - Phase 2

Phase 2 extends the multi-threaded TCP chat server with authentication, direct messaging, and offline message delivery.

## Features

- Accepts multiple TCP clients
- Uses one thread per connected client
- Supports `/register`, `/login`, `/logout`, and `/users`
- Stores salted password hashes in `data/users.json`
- Prevents duplicate logins
- Broadcasts normal chat messages from authenticated users
- Supports direct messages with `/msg <username> <message>`
- Queues direct messages for offline users and delivers them after login
- Uses a clean `include/` and `src/` project layout
- Builds with CMake and C++20 on Windows and Linux

## Architecture Overview

- `ChatServer` owns the listening socket, client thread lifecycle, connected client list, direct-message routing, and offline message queue.
- `ClientSession` owns one client connection, parses commands, sends responses, and protects socket writes with a mutex.
- `UserService` owns user credentials, salted password hashing, JSON persistence, and online/offline status.
- `SessionManager` owns the active username-to-session map and prevents duplicate logins.
- `Message` is the value type used for direct and queued offline messages.
- `Socket.hpp` isolates the small Windows/Linux socket API differences.

Shared state is protected with RAII locks. `UserService` and `SessionManager` use `std::shared_mutex` for read-heavy access, while connected clients and offline message queues use ordinary mutexes.

## Commands

```text
/register <username> <password>
/login <username> <password>
/logout
/users
/msg <username> <message>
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
