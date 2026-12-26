cmake_minimum_required(VERSION 3.20)
project(sport_status_test C CXX)

set(REPO_ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)

add_executable(test_sport_status
    test_sport_status.c
    ${REPO_ROOT}/xtrack/data_proc/sport_status_calc.c
    ${REPO_ROOT}/xtrack/utils/time_format.c
)

target_include_directories(test_sport_status PRIVATE
    ${REPO_ROOT}/xtrack
    ${REPO_ROOT}/xtrack/hal
    ${REPO_ROOT}/xtrack/data_proc
    ${REPO_ROOT}/xtrack/utils
)

target_compile_options(test_sport_status PRIVATE -Wall -Wextra -Werror -std=c11)
target_link_libraries(test_sport_status PRIVATE m)

add_executable(calc_dump
    fixtures/calc_dump.c
    ${REPO_ROOT}/xtrack/data_proc/sport_status_calc.c
)

target_include_directories(calc_dump PRIVATE
    ${REPO_ROOT}/xtrack
    ${REPO_ROOT}/xtrack/hal
    ${REPO_ROOT}/xtrack/data_proc
)

target_compile_options(calc_dump PRIVATE -Wall -Wextra -Werror -std=c11)
target_link_libraries(calc_dump PRIVATE m)

add_executable(upstream_reference fixtures/upstream_reference.cpp)
target_compile_options(upstream_reference PRIVATE -Wall -Wextra -std=c++17)

enable_testing()
add_test(NAME sport_status_calc COMMAND test_sport_status)
