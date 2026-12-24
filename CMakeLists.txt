cmake_minimum_required(VERSION 3.10.0)
project(irc VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)

add_executable(irc main.cpp)

target_include_directories(irc PRIVATE src)

target_sources(irc 
PRIVATE
    src/server.cpp
    src/parser.cpp
    src/connection.cpp
    src/error.cpp
    src/message-queue.cpp
    src/worker.cpp
)

include(CTest)
enable_testing()

add_subdirectory(tests)

set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})
include(CPack)
