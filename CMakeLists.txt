cmake_minimum_required(VERSION 3.20)
project(netchat)
set(CMAKE_CXX_STANDARD 20)
add_compile_options(-Wall -Wextra -Wpedantic)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g")
include_directories(include)
add_library(netcore src/net.cpp src/epoll.cpp src/server.cpp src/length-prefixed-protocol.cpp src/room.cpp)
add_executable(client apps/client/main.cpp)
add_executable(server apps/server/main.cpp)
target_link_libraries(server PRIVATE netcore)
include(FetchContent)
FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()

add_executable(protocol_tests tests/protocol_tests.cpp)
target_link_libraries(protocol_tests PRIVATE netcore GTest::gtest_main)
add_test(NAME protocol_tests COMMAND protocol_tests)

add_executable(room_test tests/room_test.cpp)
target_link_libraries(room_test PRIVATE netcore GTest::gtest_main)
add_test(NAME room_test COMMAND room_test)
