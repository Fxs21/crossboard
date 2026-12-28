cmake_minimum_required(VERSION 3.20)
project(map_coord_test C)

set(REPO_ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)

add_executable(test_map_coord
    test_map_coord.c
    ${REPO_ROOT}/xtrack/pages/livemap/map_coord.c
)

target_include_directories(test_map_coord PRIVATE
    ${REPO_ROOT}/xtrack/pages/livemap
)

target_compile_options(test_map_coord PRIVATE -Wall -Wextra -Werror -std=c11)
target_link_libraries(test_map_coord PRIVATE m)

enable_testing()
add_test(NAME map_coord COMMAND test_map_coord)
