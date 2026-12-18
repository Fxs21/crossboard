# crossboard

ESP32-S3 双板工程,目标硬件是 DoerS3 和 AuraS3;正式承载应用是 xtrack,同一份 App 源码同时跑 PC 模拟器和真机.

## 1. 仓库目的

同一份 App 要跑在 pin,bus,芯片和上下电时序完全不同的板子上,所以本仓库分三层:

- App 层 `xtrack/`: 平台无关,只依赖 LVGL 和 `xtrack/hal/` 接口.
- 后端: 板侧 `main/` (调 BSP public API),PC 侧 `sim/` (SDL2 显示/输入 + 模拟数据);两侧共用 `xtrack/app_sources.cmake`.
- BSP 层 `components/bsp`: 消化两块板的硬件差异,对上层暴露同一组 `bsp_xxx` public API.

## 2. 当前状态

| 部分 | 状态 |
|---|---|
| PC 模拟器 `sim/` | 可编可跑: LVGL 9.5 + SDL2,466x466 圆屏,启动页 -> 表盘页正常 |
| 板侧 `main/` | 未接入: 板侧 HAL 和 UI 接线待写,root 工程 `idf.py build` 通过 |

BSP 进度和能力见 `docs/bsp/status.md` 与 `docs/bsp/capabilities.md`;板级验证记录见各板 truth table;App 进度见 `docs/app/status.md`.

- 验证入口是 `examples/<module>/`,统一入口 `examples/build.sh`;示例只演示用法不判通过,结论记录在 truth table.
- `examples/` 当前有 11 个示例;shell 是可选调试组件,不属于 BSP.

## 3. 仓库构成

```text
xtrack/               # App 层,平台无关
sim/                  # PC 模拟器后端
main/                 # 板侧后端 (应用入口和板侧 HAL,待接入)
components/bsp/       # 唯一对外交付组件: public API + board port + 私有 driver
components/shell/     # 独立调试 shell
examples/             # 每个模块一个用法示例, build.sh 为统一入口
docs/                 # 设计,状态,接入指南和硬件事实
```

`main/` 当前是空入口,只为让 root 工程能构建;不要在 `main/` 里堆能力验证代码.

## 4. BSP 使用边界

- app 只 include `components/bsp/include/` 下的头文件.
- public API 只暴露 `esp_err_t`,基础 C 类型和 BSP 自有 `struct` / `enum`.
- 原生对象只通过明确命名的 escape hatch 暴露: `bsp_ui_get_lvgl_display()`, `bsp_ui_get_lvgl_indev()` 和 `bsp_i2c_acquire()`.
- 不做 runtime board detect,不做 board database,不做通用 bus HAL.
- 板级差异只存在于 `components/bsp/src/boards/<board>/`.

完整设计说明见 `docs/bsp/design.md`.

## 5. 快速开始

**环境要求**: ESP-IDF **v6.1.1** (含 esp32s3 工具链).

```sh
# 首次
git clone -b v6.1.1 --recursive https://github.com/espressif/esp-idf.git ~/esp/esp-idf
cd ~/esp/esp-idf && ./install.sh esp32s3

# 固件
source ~/esp/esp-idf/export.sh
idf.py build

# 板级示例
cd examples
./build.sh <module> <aura|doer> build flash monitor
```

PC 模拟器:

```sh
git submodule update --init --depth 1   # 首次
cmake -S sim -B sim/build -G Ninja
cmake --build sim/build
./sim/build/lvgl-sim                    # 需要图形环境 (WSLg 可用)
```

board 由 `components/bsp/Kconfig` 的 `CONFIG_BSP_BOARD_*` 选择;额外能力开关只有 `CONFIG_BSP_ENABLE_CAMERA`.

## 6. 提交前检查

```sh
tools/check.sh                # API/边界,依赖,残留符号和退役名检查
CHECK_BUILD=1 tools/check.sh  # 追加 idf.py build
CHECK_SIM=1 tools/check.sh    # 追加 PC 模拟器构建
```

## 7. 文档索引

全部文档,代码入口和验证入口索引见 `docs/README.md`.
