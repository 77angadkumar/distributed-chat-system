# C++20 TCP Chat Server - Phase 1

Phase 1 implements a simple multi-threaded TCP chat server.

## Features

- Accepts multiple TCP clients
- Uses one thread per connected client
- Prompts each client for a username
- Broadcasts messages to all other connected clients
- Uses a clean `include/` and `src/` project layout
- Builds with CMake and C++20

## Build

```sh
cmake -S . -B build
cmake --build build
```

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

Enter a username in each client, then type messages. Each message is broadcast to the other connected clients.
