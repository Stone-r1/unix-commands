cmake_minimum_required(VERSION 3.21)
project(wc C)

set(CMAKE_C_STANDARD 99)

# enable_testing()

add_executable(wc
        main.c
)

target_compile_options(wc PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
)