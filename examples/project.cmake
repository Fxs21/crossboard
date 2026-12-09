# examples/ 的公共 CMake 脚手架.
#
# 每个 example 是一个独立 IDF 工程, 但共享仓库的 BSP 组件和托管组件:
#   - components/bsp      被测的 BSP 本身
#   - managed_components  组件管理器拉下来的依赖 (LVGL, CO5300 等)
#
# 示例不依赖 selftest: 它们是给人看的用法说明, 不是自动化判据.

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

if(NOT DEFINED IDF_TARGET)
    set(IDF_TARGET esp32s3 CACHE STRING "ESP-IDF target" FORCE)
endif()

set(EXTRA_COMPONENT_DIRS
    "${REPO_ROOT}/components/bsp"
    "${REPO_ROOT}/managed_components"
)

# 只有 shell example 需要这个组件.
if(EXAMPLE_USES_SHELL)
    list(PREPEND EXTRA_COMPONENT_DIRS "${REPO_ROOT}/components/shell")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(DEPENDENCIES_LOCK "${CMAKE_BINARY_DIR}/dependencies.lock")
idf_build_set_property(MINIMAL_BUILD ON)
