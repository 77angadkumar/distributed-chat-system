cmake_minimum_required(VERSION 3.20)

project(ChatServerPhase3 VERSION 0.3.0 LANGUAGES CXX)

include(FetchContent)
include(CTest)

find_package(nlohmann_json CONFIG QUIET)
if (NOT nlohmann_json_FOUND)
    FetchContent_Declare(
        nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(nlohmann_json)
endif()

add_library(chat_core STATIC
    src/ChatServer.cpp
    src/ClientSession.cpp
    src/Group.cpp
    src/GroupService.cpp
    src/SessionManager.cpp
    src/UserService.cpp
)

target_include_directories(chat_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(chat_core PUBLIC cxx_std_20)
target_link_libraries(chat_core PUBLIC nlohmann_json::nlohmann_json)

if (WIN32)
    target_link_libraries(chat_core PUBLIC ws2_32)
endif()

add_executable(chat_server src/main.cpp)
target_link_libraries(chat_server PRIVATE chat_core)

if (BUILD_TESTING)
    find_package(GTest CONFIG QUIET)
    if (NOT GTest_FOUND)
        FetchContent_Declare(
            googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(googletest)
    endif()

    add_executable(chat_tests
        tests/UserServiceTests.cpp
        tests/SessionManagerTests.cpp
        tests/DirectMessagingTests.cpp
        tests/GroupServiceTests.cpp
    )

    target_link_libraries(chat_tests PRIVATE chat_core GTest::gtest_main)

    include(GoogleTest)
    gtest_discover_tests(chat_tests)
endif()
