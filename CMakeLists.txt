cmake_minimum_required(VERSION 3.20)
project(MyRedis VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

add_executable(MyRedis src/main.cpp)
target_link_libraries(MyRedis PRIVATE Threads::Threads)
