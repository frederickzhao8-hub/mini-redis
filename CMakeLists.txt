cmake_minimum_required(VERSION 3.16)

project(mini_redis VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MINI_REDIS_BUILD_TESTS "Build unit tests" ON)

find_package(Threads REQUIRED)

add_library(mini_redis_core
    src/client/resp_client.cpp
    src/concurrency/thread_pool.cpp
    src/config/config.cpp
    src/logging/logger.cpp
    src/net/socket_utils.cpp
    src/protocol/resp_parser.cpp
    src/protocol/resp_writer.cpp
    src/server/command_dispatcher.cpp
    src/server/tcp_server.cpp
    src/storage/key_value_store.cpp
)

target_include_directories(mini_redis_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(mini_redis_core
    PUBLIC
        Threads::Threads
)

target_compile_options(mini_redis_core
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

add_executable(mini_redis_server src/main.cpp)
target_link_libraries(mini_redis_server PRIVATE mini_redis_core)

add_executable(mini_redis_benchmark benchmark/main.cpp)
target_link_libraries(mini_redis_benchmark PRIVATE mini_redis_core)

if(MINI_REDIS_BUILD_TESTS)
    enable_testing()

    add_executable(mini_redis_tests
        tests/test_main.cpp
        tests/config_tests.cpp
        tests/resp_parser_tests.cpp
        tests/key_value_store_tests.cpp
        tests/command_dispatcher_tests.cpp
    )

    target_link_libraries(mini_redis_tests PRIVATE mini_redis_core)

    add_test(NAME mini_redis_tests COMMAND mini_redis_tests)
endif()
