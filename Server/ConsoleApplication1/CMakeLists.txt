cmake_minimum_required(VERSION 3.16)
project(agar_server)

set(CMAKE_CXX_STANDARD 20)

add_executable(server
    server/main.cpp
    server/server.cpp
)

find_package(Boost REQUIRED COMPONENTS system)
target_link_libraries(server PRIVATE Boost::system)
