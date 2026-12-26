cmake_minimum_required(VERSION 3.20)
project(gps_filter_test C)

set(REPO_ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)

add_executable(test_gps_filter
    test_gps_filter.c
    ${REPO_ROOT}/xtrack/data_proc/gps_filter.c
)

target_include_directories(test_gps_filter PRIVATE
    ${REPO_ROOT}/xtrack
    ${REPO_ROOT}/xtrack/hal
    ${REPO_ROOT}/xtrack/data_proc
)

target_compile_options(test_gps_filter PRIVATE -Wall -Wextra -Werror -std=c11)

enable_testing()
add_test(NAME gps_filter COMMAND test_gps_filter)
