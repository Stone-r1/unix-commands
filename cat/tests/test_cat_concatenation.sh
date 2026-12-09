#!/bin/bash

set -euo pipefail

PROJECT_DIR=$(dirname "$(dirname "$1")")
TEST_INPUT_DIR=$PROJECT_DIR/cat/tests/test_data/
# Compile
gcc -Wextra -Wpedantic -Wall -Werror -o my-cat $PROJECT_DIR/cat/main.c

# Logic:
# Run cat command first and save the output in expected.txt
# Run my-cat and save in actual.txt
# Compare them and if they are similar delete the files
# If not output where they differ and then delete (or move somewhere so user can check)

log_success() {
    printf "\033[0;32m[PASS]\033[0m %s\n" "$1"
}

log_error() {
    printf "\033[0;31m[FAIL]\033[0m %s\n" "$1"
}

compare_files() {
    diff -u expected.txt actual.txt > difference.txt
}

files_concat_without_arguments() {
	local test_number="$1"

	cat "$TEST_INPUT_DIR/something1.txt" "$TEST_INPUT_DIR/something2.txt" > expected.txt
	./my-cat "$TEST_INPUT_DIR/something1.txt" "$TEST_INPUT_DIR/something2.txt" > actual.txt

  if compare_files expected.txt actual.txt; then
  	echo "[Test $test_number]: OK"
    rm actual.txt
    rm expected.txt
    return 0
  else
		echo "[Test $test_number]: FAIL"
		cat difference.txt
		rm actual.txt
		rm expected.txt
		return 1
  fi

  rm actual.txt
  rm expected.txt
}

files_concat_with_n_argument() {
	local test_number="$1"

	cat -n "$TEST_INPUT_DIR/something1.txt" "$TEST_INPUT_DIR/something2.txt" > expected.txt
	./my-cat -n "$TEST_INPUT_DIR/something1.txt" "$TEST_INPUT_DIR/something2.txt" > actual.txt

  if compare_files expected.txt actual.txt; then
  	echo "[Test $test_number]: OK"
    rm actual.txt
    rm expected.txt
    return 0
  else
		echo "[Test $test_number]: FAIL"
		cat difference.txt
		rm actual.txt
		rm expected.txt
		return 1
  fi

  rm actual.txt
  rm expected.txt
}

files_concat_with_b_argument() {
	local test_number="$1"

	cat -b "$TEST_INPUT_DIR/something1.txt" "$TEST_INPUT_DIR/something2.txt" > expected.txt
	./my-cat -b "$TEST_INPUT_DIR/something1.txt" "$TEST_INPUT_DIR/something2.txt" > actual.txt

  if compare_files expected.txt actual.txt; then
  	echo "[Test $test_number]: OK"
    rm actual.txt
    rm expected.txt
    return 0
  else
		echo "[Test $test_number]: FAIL"
		cat difference.txt
		rm actual.txt
		rm expected.txt
		return 1
  fi

  rm actual.txt
  rm expected.txt
}

run_test() {
  local test_name="$1"
  local test_function="$2"
  local test_number="$3"

  if "$test_function" "$test_number"; then
    log_success "$test_name"
    return 0
  else
    log_error "$test_name"
    return 1
  fi
}

run_tests() {
  local failed=0

  run_test "Two files concatenation without arguments" files_concat_without_arguments "1" || ((failed++))
  run_test "Two files concatenation with -n argument" files_concat_with_n_argument "2" || ((failed++))
  run_test "Two files concatenation with -b argument" files_concat_with_b_argument "3" || ((failed++))

  echo
  echo "Tests: $((3 - failed)) passed, $failed failed"

  exit "$((failed > 0))"
}

run_tests