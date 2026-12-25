# crossboard

ESP32-S3 双板工程,目标硬件是 DoerS3 和 AuraS3;正式承载应用是 xtrack,同一份 App 源码同时跑 PC 模拟器和真机.

## 1. 仓库目的

本仓库有两个目的:

1. 验证 BSP 的设计: 两块 pin,bus,芯片和上下电时序不同的板子,通过同一组 `bsp_xxx` public API 运行.
2. 学习 xtrack 的代码设计, 并用 xtrack 验证 BSP 的设计.

代码分层和平台边界见 `docs/app/design.md` 和 `docs/bsp/design.md`;全部文档见 `docs/README.md`.

## 2. 快速开始

**环境要求**: ESP-IDF **v6.1.1** (含 esp32s3 工具链).

```sh
# 首次
git clone -b v6.1.1 --recursive https://github.com/espressif/esp-idf.git ~/esp/esp-idf
cd ~/esp/esp-idf && ./install.sh esp32s3

# root 工程
source ~/esp/esp-idf/export.sh
idf.py build
```

PC 模拟器:

```sh
git submodule update --init --depth 1   # 首次
cmake -S sim -B sim/build -G Ninja
cmake --build sim/build
./sim/build/lvgl-sim                    # 需要图形环境 (WSLg 可用)
```

板级示例的构建,烧录和换板方式见 `examples/README.md`;验证和提交前检查规则见 `AGENTS.md` §6.
