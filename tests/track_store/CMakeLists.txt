cmake_minimum_required(VERSION 3.20)
project(track_store_test C)

set(REPO_ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)

add_executable(test_track_store
    test_track_store.c
    ${REPO_ROOT}/xtrack/data_proc/track_store.c
)

target_include_directories(test_track_store PRIVATE
    ${REPO_ROOT}/xtrack
    ${REPO_ROOT}/xtrack/data_proc
)

target_compile_options(test_track_store PRIVATE -Wall -Wextra -Werror -std=c11)
target_link_libraries(test_track_store PRIVATE m)

enable_testing()
add_test(NAME track_store COMMAND test_track_store)
