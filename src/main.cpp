#include "chat/ChatServer.hpp"
#include "chat/ServerConfig.hpp"

#include <cstdint>
#include <cctype>
#include <exception>
#include <iostream>
#include <filesystem>
#include <ranges>
#include <string>

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>

namespace {

void initialize_logging() {
    std::filesystem::create_directories("logs");
    auto logger = spdlog::basic_logger_mt("server", "logs/server.log", true);
    spdlog::set_default_logger(logger);
    spdlog::set_level(spdlog::level::info);
    spdlog::flush_on(spdlog::level::warn);
}

bool is_number(const std::string& value) {
    return !value.empty() && std::ranges::all_of(value, [](unsigned char character) {
        return std::isdigit(character);
    });
}

}

int main(int argc, char* argv[]) {
    try {
        initialize_logging();

        if (argc > 1 && is_number(argv[1])) {
            chat::ChatServer server(static_cast<std::uint16_t>(std::stoi(argv[1])));
            server.run();
            return 0;
        }

        const std::filesystem::path config_path = argc > 1 ? argv[1] : "config/server.json";
        auto config = chat::ServerConfig::load(config_path);
        chat::ChatServer server(std::move(config));
        server.run();
    } catch (const std::exception& exception) {
        spdlog::critical("Server error: {}", exception.what());
        std::cerr << "Server error: " << exception.what() << '\n';
        return 1;
    }

    return 0;
}
