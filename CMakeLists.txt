cmake_minimum_required(VERSION 3.5.0)
project(labwork1 VERSION 0.1.0 LANGUAGES C)
set(CMAKE_C_COMPILER clang)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_FLAGS_DEBUG "-Wall -Wextra -pedantic -Wconversion -Werror=format-security -Werror=implicit-function-declaration -ftrapv -fsanitize=address,undefined -g")
set(CMAKE_C_FLAGS_RELEASE "-O2 -Wall -Wextra -pedantic -Wconversion -Werror=format-security -Werror=implicit-function-declaration")

file(GLOB SOURCES src/*.c src/*.h)
add_executable(AnalyzeLog ${SOURCES})
