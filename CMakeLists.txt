cmake_minimum_required(VERSION 3.16)
project(flux CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS_DEBUG   "-g -O0 -Wall -Wextra -Wpedantic")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -Wall -Wextra")

include_directories(include)

add_executable(flux
    src/main.cpp
    src/editor.cpp
    src/renderer.cpp
    src/input_handler.cpp
    src/file_io.cpp
    src/undo_stack.cpp
    src/clipboard.cpp
    src/search.cpp
    src/syntax.cpp
)

target_compile_options(flux PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wno-unused-parameter
)

# On macOS, no extra libraries needed (termios is in libc)
# On Linux you might need -lutil for openpty, but not needed here
