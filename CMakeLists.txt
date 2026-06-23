cmake_minimum_required(VERSION 3.20)

project(ChatServerPhase1 VERSION 0.1.0 LANGUAGES CXX)

add_executable(chat_server
    src/main.cpp
    src/ChatServer.cpp
    src/ClientSession.cpp
)

target_include_directories(chat_server
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(chat_server PRIVATE cxx_std_20)

if (WIN32)
    target_link_libraries(chat_server PRIVATE ws2_32)
endif()
