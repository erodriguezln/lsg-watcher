cmake_minimum_required(VERSION 4.2)
project(watcher)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(watcher cli.cpp core/watcher.cpp)

find_program(NODE_EXECUTABLE NAMES node REQUIRED)

execute_process(
    COMMAND ${NODE_EXECUTABLE} -p "process.versions.node"
    OUTPUT_VARIABLE NODE_VERSION
    RESULT_VARIABLE NODE_VERSION_RESULT
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

execute_process(
    COMMAND ${NODE_EXECUTABLE} -p "process.versions.napi"
    OUTPUT_VARIABLE NODE_API_VERSION
    RESULT_VARIABLE NODE_API_VERSION_RESULT
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

if(NOT NODE_VERSION_RESULT EQUAL 0 OR NODE_VERSION STREQUAL "")
    message(FATAL_ERROR "Failed to read Node.js version from ${NODE_EXECUTABLE}")
endif()

if(NOT NODE_API_VERSION_RESULT EQUAL 0 OR NODE_API_VERSION STREQUAL "")
    message(FATAL_ERROR "Failed to read Node-API version from ${NODE_EXECUTABLE}")
endif()

set(NODE_ADDON_API_INCLUDE_DIR
    ${CMAKE_CURRENT_SOURCE_DIR}/node_modules/node-addon-api
)

file(TO_CMAKE_PATH
    "$ENV{LOCALAPPDATA}/node-gyp/Cache/${NODE_VERSION}/include/node"
    NODE_INCLUDE_DIR
)

if(NOT EXISTS "${NODE_INCLUDE_DIR}/node_api.h")
    message(FATAL_ERROR "Node headers not found at ${NODE_INCLUDE_DIR}. Run npm install or node-gyp install.")
endif()

add_library(watcher_native_intellisense OBJECT
    src/watcher.h
    src/watcher.cc
    core/watcher.cpp
)

target_include_directories(watcher_native_intellisense PRIVATE
    ${NODE_ADDON_API_INCLUDE_DIR}
    ${NODE_INCLUDE_DIR}
)

target_compile_definitions(watcher_native_intellisense PRIVATE
    BUILDING_NODE_EXTENSION
    NAPI_CPP_EXCEPTIONS
    NAPI_VERSION=${NODE_API_VERSION}
)
