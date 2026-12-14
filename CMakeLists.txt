cmake_minimum_required(VERSION 3.10)
project(EscapeHallway LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

file(GLOB GAME_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
add_executable(EscapeHallway ${GAME_SOURCES})

if(MSVC)
    target_compile_options(EscapeHallway PRIVATE /W4)
else()
    target_compile_options(EscapeHallway PRIVATE -Wall -Wextra)
endif()

# MinGW: link the C++ runtime statically, so the exe needs no extra DLLs.
if(MINGW)
    target_link_options(EscapeHallway PRIVATE -static)
endif()

# GCC 8 keeps std::filesystem in a separate library.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.0)
    target_link_libraries(EscapeHallway PRIVATE stdc++fs)
endif()

# Copy the levels next to the executable so it can run straight from the build folder.
add_custom_command(TARGET EscapeHallway POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/levels $<TARGET_FILE_DIR:EscapeHallway>/levels)
