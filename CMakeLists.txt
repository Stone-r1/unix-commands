cmake_minimum_required(VERSION 3.21)
project(untitled1 C)

set(CMAKE_C_STANDARD 23)

enable_testing()

add_executable(untitled1
        cat/main.c
)

target_compile_options(untitled1 PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
)

add_test(
        NAME test_cat_interactive
        COMMAND bash
            ${CMAKE_SOURCE_DIR}/cat/tests/test_cat_interactive.sh
            $<TARGET_FILE:untitled1>
)

add_test(
        NAME test_cat_files
        COMMAND bash
        ${CMAKE_SOURCE_DIR}/cat/tests/test_cat_files.sh
        $<TARGET_FILE:untitled1>
)

add_test(
        NAME test_cat_concatenation
        COMMAND bash
        ${CMAKE_SOURCE_DIR}/cat/tests/test_cat_concatenation.sh
        $<TARGET_FILE:untitled1>
)