cmake_minimum_required(VERSION 3.20)
project(nmea_parser_test C)

set(REPO_ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)

add_executable(test_nmea_parser
    test_nmea_parser.c
    ${REPO_ROOT}/xtrack/data_proc/nmea_parser.c
)

target_include_directories(test_nmea_parser PRIVATE
    ${REPO_ROOT}/xtrack
    ${REPO_ROOT}/xtrack/hal
    ${REPO_ROOT}/xtrack/data_proc
)

target_compile_options(test_nmea_parser PRIVATE -Wall -Wextra -Werror -std=c11)
target_link_libraries(test_nmea_parser PRIVATE m)

enable_testing()
add_test(NAME nmea_parser COMMAND test_nmea_parser)
