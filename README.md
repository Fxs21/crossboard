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
export CPATH=$HOME/.local/sdl2-dev/usr/include          # 本机 SDL2
export LIBRARY_PATH=$HOME/.local/sdl2-dev/usr/lib/x86_64-linux-gnu
cmake -S sim -B sim/build -G Ninja
cmake --build sim/build
./sim/build/lvgl-sim                    # 需要图形环境 (WSLg 可用)
```

默认运行的是我们版本的 AuraS3 466x466 圆屏模拟器. 常用参数:

```sh
# 矩形 480x320 视图
SIM_WIDTH=480 SIM_HEIGHT=320 SIM_ROUND=0 ./sim/build/lvgl-sim

# 固定电源场景 (charging | done | discharging | no_battery | invalid), 默认运行 100 秒充放电循环
SIM_POWER_MODE=charging ./sim/build/lvgl-sim

# 关闭模拟器的 IMU 或 MAG 假数据, 验证 N/A 显示
SIM_IMU_MODE=invalid SIM_MAG_MODE=invalid ./sim/build/lvgl-sim

# 离线地图目录 (默认 map/wuhan-level18), 目录内需是转换后的 .bin 瓦片; 地图瓦片不放入仓库
SIM_MAP_DIR=$HOME/esp/maps/wuhan-level18 ./sim/build/lvgl-sim

# 地图瓦片使用 GCJ-02 坐标时关闭, 默认按 WGS84 处理
SIM_MAP_WGS84=0 ./sim/build/lvgl-sim

# 模拟器开机亮度 (0..100, 默认 100)
SIM_BRIGHTNESS=40 ./sim/build/lvgl-sim

# 生成截图后退出, 同时检查圆屏内容是否越界 (默认截图时已越过开机动画进入表盘)
SIM_SHOT=/tmp/frame.ppm SIM_SHOT_DELAY=10500 ./sim/build/lvgl-sim
```

Clock 页有 8 套表盘主题 (minimal, segment, analog, m5_classic, m5_simple, m5_big_number, m5_number_flow, dot_matrix): 在 Clock 页左右滑动切换上一套/下一套, 向上滑动返回主界面; 单击不再退出 Clock.

模拟器默认提供模拟的 GPS、IMU、MAG 和电池数据用于 UI 验证; `SIM_POWER_MODE`, `SIM_IMU_MODE`, `SIM_MAG_MODE` 可固定或关闭对应数据. 存储卡片读取主机根文件系统; RTC 使用主机系统时间. 地图页从 `SIM_MAP_DIR` 读取 LVGL 二进制瓦片 (`<level>/<tileX>/<tileY>.bin`, RGB565 + LZ4), 默认目录为仓库根目录的 `map/wuhan-level18`, 默认按 WGS84 坐标处理; PNG 到 `.bin` 的原地转换见 `tools/convert_map_png_to_bin.py` 和 `docs/app/map-tiles.md`. 目录不存在时仍可运行, 地图区域显示白底并记录警告. 地图铺满整个屏幕, 右侧 `+ / -` 按钮通过触屏/鼠标切换 12..18 级, 底部条左侧 Home 按钮返回 Dialplate, 右侧显示速度/里程/时间, 地图进入使用与全局一致的 500 ms 上滑动画. 地图瓦片文件较大, 不入库.

原版 X-Track 模拟器不在本仓库中, 上游源码在 `https://github.com/FASTSHIFT/X-TRACK`, 对应 `Software/X-Track/LinuxSDL2` 目录:

```sh
cd Software/X-Track/LinuxSDL2
make -j
./xtrack
```

上游 LinuxSDL2 模拟器默认 480x320; 它从相对路径读取地图和保存数据, 因此需要从该目录运行, 并准备 `../../../` 下的地图/系统数据文件.

板级示例的构建,烧录和换板方式见 `examples/README.md`;验证和提交前检查规则见 `AGENTS.md` §6.