#pragma once

#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <WinSock2.h>
    #include <WS2tcpip.h>

namespace chat {
using SocketHandle = SOCKET;
inline constexpr SocketHandle invalid_socket = INVALID_SOCKET;

inline void close_socket(SocketHandle socket) {
    closesocket(socket);
}

inline void shutdown_socket(SocketHandle socket) {
    shutdown(socket, SD_BOTH);
}
}
#else
    #include <arpa/inet.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <unistd.h>

namespace chat {
using SocketHandle = int;
inline constexpr SocketHandle invalid_socket = -1;

inline void close_socket(SocketHandle socket) {
    close(socket);
}

inline void shutdown_socket(SocketHandle socket) {
    shutdown(socket, SHUT_RDWR);
}
}
#endif
