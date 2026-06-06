cmake_minimum_required(VERSION 4.2)
project(watcher)

set(CMAKE_CXX_STANDARD 20)

add_executable(watcher cli.cpp core/watcher.cpp)
