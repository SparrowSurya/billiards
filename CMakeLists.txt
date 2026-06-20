cmake_minimum_required(VERSION 3.16)

project(app CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Disable raylib examples and extras
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)

# Add raylib
add_subdirectory(external/raylib)

# Your executable
add_executable(app
    src/main.cpp
    src/physics.cpp
    src/ball.cpp
    src/table.cpp
    src/cue.cpp
    src/game.cpp
)

target_include_directories(app PRIVATE
    src
    include
)
# Link raylib
target_link_libraries(app PRIVATE raylib)

# Linux needs these explicitly sometimes
if (UNIX AND NOT APPLE)
    target_link_libraries(app PRIVATE m dl pthread)
endif()
