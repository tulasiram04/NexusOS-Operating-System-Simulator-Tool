cmake_minimum_required(VERSION 3.15)
project(NexusOS LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Enable compiler warnings
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra)
endif()

# Include directories
include_directories(include)

# Recursively locate source files
file(GLOB_RECURSE SOURCES
    src/*.cpp
    main.cpp
)

# Main executable
add_executable(NexusOS ${SOURCES} resource.rc)

# Thread support
find_package(Threads REQUIRED)
target_link_libraries(NexusOS PRIVATE Threads::Threads)

if(MINGW)
    # Bypass windres preprocessor space-in-path bug by omitting includes/defines
    set(CMAKE_RC_COMPILE_OBJECT "<CMAKE_RC_COMPILER> -O coff -i <SOURCE> -o <OBJECT>")
    target_link_options(NexusOS PRIVATE -static-libgcc -static-libstdc++ -static)
endif()
