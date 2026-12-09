cmake_minimum_required(VERSION 3.16)

# examples/<module>: 单个模块的使用示例, 一个独立的 IDF 工程.
#
# 与仓库根工程共享同一份 BSP 组件和 managed_components.
# 目录名就是模块名, 这里只用它给工程起个名字.
get_filename_component(EXAMPLE_MODULE "${CMAKE_CURRENT_LIST_DIR}" NAME)

set(EXAMPLE_APP_NAME example_${EXAMPLE_MODULE})
include("${CMAKE_CURRENT_LIST_DIR}/../project.cmake")
project(${EXAMPLE_APP_NAME})
