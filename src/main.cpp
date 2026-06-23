#include "chat/ChatServer.hpp"

#include <cstdint>
#include <exception>
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::uint16_t port = 5000;

    if (argc > 1) {
        port = static_cast<std::uint16_t>(std::stoi(argv[1]));
    }

    try {
        chat::ChatServer server(port);
        server.run();
    } catch (const std::exception& exception) {
        std::cerr << "Server error: " << exception.what() << '\n';
        return 1;
    }

    return 0;
}
