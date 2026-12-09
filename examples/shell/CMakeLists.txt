cmake_minimum_required(VERSION 3.16)

# examples/shell: 调试 REPL 示例.
#
# shell 是可选的调试组件, 不在 components/bsp 里. 打开 EXAMPLE_USES_SHELL
# 让脚手架把 components/shell 加进额外组件目录.
get_filename_component(EXAMPLE_MODULE "${CMAKE_CURRENT_LIST_DIR}" NAME)

set(EXAMPLE_USES_SHELL ON)
set(EXAMPLE_APP_NAME example_${EXAMPLE_MODULE})
include("${CMAKE_CURRENT_LIST_DIR}/../project.cmake")
project(${EXAMPLE_APP_NAME})
