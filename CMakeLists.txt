cmake_minimum_required(VERSION 3.20)

project(ChatServerPhase4 VERSION 0.4.0 LANGUAGES CXX)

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

if (WIN32 AND NOT PostgreSQL_ROOT)
    foreach(candidate_root
        "C:/Program Files/PostgreSQL/18"
        "C:/Program Files/PostgreSQL/17"
        "C:/Program Files/PostgreSQL/16"
        "C:/Program Files/PostgreSQL/15"
    )
        if (EXISTS "${candidate_root}/include/libpq-fe.h")
            set(PostgreSQL_ROOT "${candidate_root}")
            set(PostgreSQL_INCLUDE_DIR "${candidate_root}/include")
            set(PostgreSQL_LIBRARY "${candidate_root}/lib/libpq.lib")
            break()
        endif()
    endforeach()
endif()

find_package(PostgreSQL REQUIRED)

find_package(spdlog CONFIG QUIET)
if (NOT spdlog_FOUND)
    FetchContent_Declare(
        spdlog
        URL https://github.com/gabime/spdlog/archive/refs/tags/v1.14.1.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(spdlog)
endif()

add_library(chat_core STATIC
    src/ChatServer.cpp
    src/ClientSession.cpp
    src/DatabaseManager.cpp
    src/Group.cpp
    src/GroupService.cpp
    src/MessageService.cpp
    src/ServerConfig.cpp
    src/SessionManager.cpp
    src/UserService.cpp
)

target_include_directories(chat_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(chat_core PUBLIC cxx_std_20)
target_link_libraries(chat_core
    PUBLIC
        nlohmann_json::nlohmann_json
        PostgreSQL::PostgreSQL
        spdlog::spdlog
)

if (WIN32)
    target_link_libraries(chat_core PUBLIC ws2_32)
endif()

add_executable(chat_server src/main.cpp)
target_link_libraries(chat_server PRIVATE chat_core)

if (WIN32 AND PostgreSQL_ROOT AND EXISTS "${PostgreSQL_ROOT}/bin")
    add_custom_command(TARGET chat_server POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${PostgreSQL_ROOT}/bin"
            "$<TARGET_FILE_DIR:chat_server>"
    )
endif()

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
        tests/DatabaseManagerTests.cpp
    )

    target_link_libraries(chat_tests PRIVATE chat_core GTest::gtest_main)

    if (WIN32 AND PostgreSQL_ROOT AND EXISTS "${PostgreSQL_ROOT}/bin")
        add_custom_command(TARGET chat_tests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${PostgreSQL_ROOT}/bin"
                "$<TARGET_FILE_DIR:chat_tests>"
        )
    endif()

    include(GoogleTest)
    gtest_discover_tests(chat_tests DISCOVERY_MODE PRE_TEST)
endif()
