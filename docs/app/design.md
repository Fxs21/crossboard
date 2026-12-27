# xtrack App 层设计

xtrack 是本仓库的正式承载应用 (骑行码表), 代码在 `xtrack/`. 本文档说明 App 层的分层, 平台边界, 依赖和资源流水线; 进度和已知限制见 `docs/app/status.md`, 代码风格见 `docs/app/coding-conventions.md`, BSP 侧见 `docs/bsp/design.md`.

## 1. 分层

同一份 App 源码有两个后端:

- App 层 `xtrack/`: 平台无关, 只依赖 LVGL, C 标准库和 `xtrack/hal/*.h`;不 include SDL, ESP-IDF 或 BSP 头文件.
- 后端: PC 侧 `sim/` (SDL2 显示/输入, 模拟 HAL, `lv_conf.h`);板侧 `main/` (板侧 HAL + 调 BSP public API 的 UI 接线);两侧共用 `xtrack/` 源码.

App 层源清单的唯一出处是 `xtrack/app_sources.cmake`: `xtrack/CMakeLists.txt` (IDF 组件包装) 和 `sim/CMakeLists.txt` 都 include 它, 两边编的是同一份源码, 不存在拷贝. 构建命令见根 `README.md` §2.

## 2. 目录职责

| 路径 | 归属 | 说明 |
|---|---|---|
| `xtrack/app.c` `app.h` | App | 初始化顺序: DataCenter -> DataProc -> StatusBar -> PageManager |
| `xtrack/page_manager/` | App | 页面栈, 状态机, 动画, 拖动返回 (对应上游 X-TRACK 的 PageManager) |
| `xtrack/pages/` | App | startup / dialplate / livemap / system_infos / status_bar |
| `xtrack/data_center/` | App | 账号式发布订阅总线 (含双缓冲) |
| `xtrack/data_proc/` | App | 中间层节点: clock / gps / power / sport_status, 把 HAL 数据推给 DataCenter;纯组件 `nmea_parser.*`, `gps_filter.*`, `track_simplifier.*`, `sport_status_calc.*` 不依赖总线或 LVGL |
| `xtrack/resource/` | App | `resource_pool.c` + `image/*.c` (图标, 生成物) + `font/*.c` (与上游同源字库) |
| `xtrack/utils/` | App | `log.h`, `time_format.*`, `ds/` (vector, dbl_buf) |
| `xtrack/hal/` | HAL 接口 | `hal.h`, `hal_clock.h`, `hal_gps.h`, `hal_power.h`, `hal_display.h` 接口声明 + `hal_init.c` 统一入口 |
| `xtrack/assets/` | 资源源文件 | 图标 PNG/AI/TTF + `convert_images.sh` |
| `xtrack/third_party/` | 依赖 | `uthash` (vendored) |
| `sim/` | PC 后端 | `main.c` 入口, `hal/hal_sdl.*`, `hal_clock.c`, `hal_gps.c`, `hal_power.c`, `hal_display.c` (模拟数据,CSV/GPX 回放与显示几何), `lv_conf.h`, `third_party/lvgl` (submodule) |
| `tests/` | 主机测试 | 按组件分目录: `nmea_parser`, `gps_filter`, `track_simplifier`, `sport_status`;`tests/run_all.sh` 统一入口 |
| `main/` | 板侧后端 | 应用入口和板侧 HAL;当前接入 AuraS3 的显示, RTC, PMU 电源/电池状态, GNSS 为无定位 stub |

## 3. 平台边界

- App 层不许出现 SDL / ESP-IDF / BSP 头文件;`tools/check.sh` 的 xtrack 边界检查强制, 同时拦截 sim 专用的 `hal_sdl.h`.
- 平台差异全部由 HAL 实现消化: App 只依赖 `xtrack/hal/*.h` 的接口.
- 板侧 HAL 只调 BSP public API,不 include board port 或私有 driver 头文件.
- `hal_init()` 是所有 HAL 模块的统一初始化入口;新增模块时写 `hal_<module>.h/.c` 并挂进 `hal_init.c`.

## 4. 依赖和配置的两个来源

| | PC 模拟器 | 板子 |
|---|---|---|
| LVGL 来源 | `sim/third_party/lvgl` (submodule) | IDF 组件管理器拉的 `lvgl/lvgl` |
| LVGL 配置 | `sim/lv_conf.h` | `sdkconfig` (Kconfig) |
| 字体开关 | `lv_conf.h` 的 `LV_FONT_MONTSERRAT_*`;App 私有字库随源码编译 | `sdkconfig.defaults` (已开 LVGL 默认字体 14/16/32/48;App 私有字库随源码编译) |
| 显示尺寸 | `SIM_WIDTH` / `SIM_HEIGHT` / `SIM_ROUND` (默认 466x466 圆屏) | `bsp_display_get_desc()` 的板级宽高 |

所以"PC 上能编, 板子上编不过"的第一嫌疑永远是字体/功能开关不同源;App 用到的 LVGL 功能两边都要开.

### 显示几何

App 不直接读板级宽高: `hal_display_get_info()` 返回 `width`, `height`, `is_round` 和圆屏内接正方形的 `safe_width` / `safe_height`. PC 端由 `sim/hal/hal_display.c` 从环境变量算出,板侧由板级 HAL 按面板返回. 圆屏页面把内容放在 `safe_width x safe_height` 安全区内,不依赖面板把无效区压黑.

### 数据验证

`dp_gps.c` 只从 `hal_gps_get_info()` 取数,`SportStatus` 只做累计. 因此 PC 和板侧共用同一套后级链路,PC 端通过替换 HAL 输入即可复现固定场景:

- `sim/hal/hal_gps.c` 默认生成圆轨迹;`SIM_GPS_FILE=<csv 或 gpx>` 改为回放固定数据.
- `SIM_REPLAY_OUT=<csv>` 启用无窗口回放,虚拟 LVGL 时钟推进整个 App,并逐次导出 `SportStatus`.
- `tests/sport_status/` 对纯计算做主机单测,用上游 TinyGPS++/`DP_SportStatus` 公式做对账,并对回放结果做断言. 用法见 `docs/app/status.md`.

### GPS 纯组件

三个组件都不依赖 LVGL/DataCenter, 输入输出都由调用方提供, 便于主机单测和后续接到 HAL:

- `nmea_parser.*`: 流式解析原始字节, 支持任意两字母 talker 的 RMC/GGA, 校验和与字段合法性检查, 更新 `hal_gps_info_t`.
- `gps_filter.*`: 只做有效性/卫星数状态分类 (`NO_FIX` / `UNSTABLE` / `FIXED`), 不做位置或速度平滑.
- `track_simplifier.*`: 在线折线简化, 首点保留、共线点丢弃、偏移超阈值或方向反转时输出锚点, 输出缓冲区由调用方提供.

### 圆屏字体与布局

466x466 圆屏使用单独的字号档 (`bahnschrift_18/22/44/90` 和 `agencyb_50`), 矩形屏保留上游 480x320 的字号 (`bahnschrift_13/17/32/65`, `agencyb_36`). 表盘的速度面板在圆屏上采用整体居中的弹性布局, 避免文字只按顶部偏移导致纵向偏心. 新字号由 `xtrack/assets/*.ttf` 经 `lv_font_conv` 生成, 输出在 `xtrack/resource/font/`, 通过 `resource_pool` 取用.

### 电源数据

`hal_power_info_t` 用 `valid`, `battery_present`, `usb_present`, `power_state`, `charge_state` 和带 -1 哨兵的电量/电压字段描述 PMU 状态; PMU 温度是芯片温度, 不是电池温度. AuraS3 的 `main/hal_power.c` 映射 `bsp_pmu_status_t`, 没有 PMU 的板保持 `valid=0`. 模拟器 `sim/hal/hal_power.c` 默认循环充放电, `SIM_POWER_MODE=<charging|done|discharging|no_battery|invalid>` 可固定场景. SystemInfos 的 Battery 卡片显示 Power/Stage/Usage/Voltage/USB/System/PMU Temp 七行, StatusBar 在没有有效电池数据时显示 `--`.

### LVGL 版本纪律

实测 (2026-09-17): PC 侧 submodule 与板侧 registry 包 (`lvgl/lvgl` 9.5.0) 的 `src/` 源码树逐字节相同, 差异只在打包外围 (`.github`, `CHECKSUMS.json` 等), 不参与编译.

- 升 LVGL 时两侧一起升, 并把 submodule 钉到与 registry 相同的那一个 tag.
- `git describe` 不能当版本依据: LVGL 的 `v9.5.0` 标签不在 master 的祖先链里, submodule 的 `git describe` 会报 `v9.3.0-992-g85aa60d18`, 实际内容就是 9.5.0.

## 5. 资源流水线

`xtrack/assets/` 放图标源文件 (PNG + AI/TTF),`xtrack/assets/convert_images.sh` 调 LVGL 的 `LVGLImage.py` 生成 `xtrack/resource/image/*.c` (ARGB8888).

- 生成物不要手改: 换图标改 `assets/`, 再重跑脚本.
- 生成文件头部的 `#if defined(LV_LVGL_H_INCLUDE_SIMPLE)` 是生成器模板, PC 和板子两端都能正确解析, 不要动.
