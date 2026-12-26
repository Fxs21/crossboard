cmake_minimum_required(VERSION 3.20)
project(track_simplifier_test C)

set(REPO_ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)

add_executable(test_track_simplifier
    test_track_simplifier.c
    ${REPO_ROOT}/xtrack/data_proc/track_simplifier.c
)

target_include_directories(test_track_simplifier PRIVATE
    ${REPO_ROOT}/xtrack
    ${REPO_ROOT}/xtrack/data_proc
)

target_compile_options(test_track_simplifier PRIVATE -Wall -Wextra -Werror -std=c11)
target_link_libraries(test_track_simplifier PRIVATE m)

enable_testing()
add_test(NAME track_simplifier COMMAND test_track_simplifier)
