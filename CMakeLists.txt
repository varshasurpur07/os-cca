cmake_minimum_required(VERSION 3.15)
project(LinuxDiskSpaceAnalyzer VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Optimization and warning flags
if (MSVC)
    add_compile_options(/W4 /O2)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -O2)
endif()

include_directories(include)

set(SOURCES
    src/main.cpp
    src/ThreadPool.cpp
    src/FileSystem.cpp
    src/Scanner.cpp
    src/Tui.cpp
)

add_executable(disk_analyzer ${SOURCES})

# Threading library (POSIX threads / pthreads)
find_package(Threads REQUIRED)
target_link_libraries(disk_analyzer PRIVATE Threads::Threads)

if (WIN32)
    # Target Windows console subsystem
    target_link_libraries(disk_analyzer PRIVATE)
endif()
