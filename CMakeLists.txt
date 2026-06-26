cmake_minimum_required(VERSION 3.12)
project(cvcs LANGUAGES CXX)

# Require C++17 or newer
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Find system ZLIB dependency
find_package(ZLIB REQUIRED)

# Executable target containing all Phase 1 source files
add_executable(cvcs
    src/main.cpp
    src/cli_parser.cpp
    src/crypto.cpp
    src/compression.cpp
    src/repository.cpp
    src/object.cpp
    src/index.cpp
    src/diff.cpp
    src/utils.cpp
    src/test_runner.cpp
)

# Target include directories
target_include_directories(cvcs PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Link ZLIB
target_link_libraries(cvcs PRIVATE ZLIB::ZLIB)

# Enable strict warning levels to ensure production-grade code quality
if(MSVC)
    target_compile_options(cvcs PRIVATE /W4 /WX)
else()
    target_compile_options(cvcs PRIVATE -Wall -Wextra -Wpedantic -Werror -O2)
endif()
