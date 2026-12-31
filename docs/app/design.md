# xtrack App 层设计

xtrack 是本仓库的正式承载应用 (骑行码表), 代码在 `xtrack/`. 本文档说明 App 层的分层, 平台边界, 依赖和资源流水线; 进度和已知限制见 `docs/app/status.md`, 代码风格见 `docs/app/coding-conventions.md`, BSP 侧见 `docs/bsp/design.md`.

## 1. 分层

同一份 App 源码有两个后端:

- App 层 `xtrack/`: 平台无关, 只依赖 LVGL, C 标准库和 `xtrack/hal/*.h`;不 include SDL, ESP-IDF 或 BSP 头文件.
- 后端: PC 侧 `sim/` (SDL2 显示/输入, 模拟 HAL, `lv_conf.h`);板侧 `main/` (板侧 HAL + 调 BSP public API 的 UI 接线);两侧共用 `xtrack/` 源码.

App 层源清单的唯一出处是 `xtrack/app_sources.cmake`: `xtrack/CMakeLists.txt` (IDF 组件包装) 和 `sim/CMakeLists.txt` 都 include 它, 两边编的是同一份源码, 不存在拷贝. 构建命令见根 `README.md` §2.

## 2. 目录职责

(风格要求见 `docs/app/coding-conventions.md`; 地图页视图因 widget 较多拆为 `livemap_view.c` (状态, 帧与轨迹更新, 对外 API) 与 `livemap_view_widgets.c` (控件创建: HUD/缩放/加载动画), 前者通过内部头 `livemap_view_internal.h` 调用后者.)

| 路径 | 归属 | 说明 |
|---|---|---|
| `xtrack/app.c` `app.h` | App | 初始化顺序: DataCenter -> DataProc -> StatusBar -> PageManager |
| `xtrack/page_manager/` | App | 页面栈, 状态机, 动画, 拖动返回 (对应上游 X-TRACK 的 PageManager) |
| `xtrack/pages/` | App | startup / dialplate / clock / livemap / system_infos / brightness / status_bar |
| `xtrack/data_center/` | App | 账号式发布订阅总线 (含双缓冲) |
| `xtrack/data_proc/` | App | 中间层节点: clock / gps / imu / mag / power / storage / sys_config / sport_status / track, 把 HAL 数据推给 DataCenter;纯组件 `nmea_parser.*`, `gps_filter.*`, `track_store.*`, `track_simplifier.*`, `sport_status_calc.*` 不依赖 LVGL |
| `xtrack/pages/livemap/` | App | 地图页 (瓦片显示, 缩放, 轨迹绘制); `livemap_view_widgets.c` 放纯控件创建, `livemap_view.c` 放视图状态与更新逻辑 |
| `xtrack/utils/` | App | `log.h`, `time_format.*`, `map_coord.*` (WGS84/GCJ-02 与瓦片像素转换), `ds/` (vector) |
| `xtrack/resource/` | App | `resource_pool.c` + `image/*.c` (图标, 生成物) + `font/*.c` (与上游同源字库) |
| `xtrack/hal/` | HAL 接口 | `hal.h`, `hal_clock.h`, `hal_gps.h`, `hal_imu.h`, `hal_mag.h`, `hal_map.h`, `hal_power.h`, `hal_storage.h`, `hal_display.h`, `hal_thread.h`, `hal_backlight.h` 接口声明 + `hal_init.c` 统一入口 |
| `xtrack/assets/` | 资源源文件 | 图标 PNG/AI/TTF + `convert_images.sh` |
| `xtrack/third_party/` | 依赖 | `uthash` (vendored) |
| `sim/` | PC 后端 | `main.c` 入口, `hal/hal_sdl.*`, `hal_backlight.c`, `hal_clock.c`, `hal_gps.c`, `hal_imu.c`, `hal_mag.c`, `hal_map.c`, `hal_power.c`, `hal_storage.c`, `hal_display.c` (主机时间/存储/离线地图, 默认模拟 GPS/IMU/MAG/电池, `SIM_*` 可固定场景或关闭数据), `lv_conf.h`, `third_party/lvgl` (submodule) |
| `tests/` | 主机测试 | 按组件分目录: `nmea_parser`, `gps_filter`, `track_simplifier`, `track_store`, `map_coord`, `sport_status`;`tests/run_all.sh` 统一入口 |
| `main/` | 板侧后端 | 应用入口和板侧 HAL;当前接入 AuraS3 的显示与背光亮度, RTC, IMU, PMU 电源/电池状态和 SD 卡, GNSS 为无定位 stub, 离线地图从 `/sdcard/MAP` 读取 `.bin` 瓦片 (`main/hal_map.c`) |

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
| 字体开关 | `lv_conf.h` 的 `LV_FONT_MONTSERRAT_*`;App 私有字库随源码编译 | `sdkconfig.defaults` (已开 LVGL 默认字体 12/16/18/32/48;App 私有字库随源码编译) |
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

四个组件都不依赖 LVGL/DataCenter, 输入输出都由调用方提供, 便于主机单测和后续接到 HAL:

- `nmea_parser.*`: 流式解析原始字节, 支持任意两字母 talker 的 RMC/GGA, 校验和与字段合法性检查, 更新 `hal_gps_info_t`.
- `gps_filter.*`: 只做有效性/卫星数状态分类 (`NO_FIX` / `UNSTABLE` / `FIXED`), 不做位置或速度平滑.
- `track_simplifier.*`: 在线折线简化, 首点保留、共线点丢弃、偏移超阈值或方向反转时输出锚点, 输出缓冲区由调用方提供; 参考线固定为"上次输出点 -> 建立参考线的点", 不会随最新输入点旋转, 曲线轨迹能保留足够锚点呈现圆弧.
- `track_store.*`: 动态轨迹存储, 以 18 级地图像素坐标保存点, 相邻点移动至少 2 px 才采样; 底层数组按需扩容, 默认内存预算 256 KB, 达到预算后覆盖最旧点; 由 `dp_track` 节点在 100 ms 定时器上从 GPS 拉取并写入, 地图页只读取并进行显示简化.

### 圆屏字体与布局

466x466 圆屏使用单独的字号档 (`bahnschrift_18/22/44/90` 和 `agencyb_50`), 矩形屏保留上游 480x320 的字号 (`bahnschrift_13/17/32/65`, `agencyb_36`). 表盘的速度面板在圆屏上采用整体居中的弹性布局, 避免文字只按顶部偏移导致纵向偏心. 新字号由 `xtrack/assets/*.ttf` 经 `lv_font_conv` 生成, 输出在 `xtrack/resource/font/`, 通过 `resource_pool` 取用.

### 状态栏与地图布局

状态栏支持 `TRANSP` (透明底白字, 深色页面) 和 `BLACK` (半透明黑色圆角矩形底白字, 地图页) 两种样式; 表盘页和系统信息页使用 `TRANSP`, 系统信息页黑底上状态栏直接融入背景; 地图页使用 `BLACK`, 状态栏作为顶部独立圆角矩形叠在地图上, 不再使用顶部渐变遮罩, 地图顶部保持可见. 页面切换时直接设置样式, 不做背景色过渡, 避免出现灰底闪烁. 地图页底部改为一条统一的半透明黑色胶囊: Home 图标在左, 速度/里程/时间在右, 由竖线分隔, 叠在全屏地图上, 与状态栏风格一致; 地图顶部不再被渐变遮罩压白.

### 离线地图

PC 模拟器和板侧共用同一套 LVGL 二进制瓦片 (`.bin`, RGB565 + LZ4):

- 瓦片由源 PNG (`<src>/<level>/<tileX>/<tileY>.png`) 经 `tools/convert_map_png_to_bin.py` (原地) 或 `tools/convert_map_tiles.py` (指定目录) 转换为 LVGL 二进制 `.bin` (LVGL 9 头格式, RGB565 + LZ4), 输出 `<dst>/<level>/<tileX>/<tileY>.bin`; 格式细节, 转换命令和 SD 卡要求见 `docs/app/map-tiles.md`; 模拟器默认从仓库根目录的 `map/wuhan-level18` 读取, 可用 `SIM_MAP_DIR` 指定其他目录, 板侧固定在 SD 卡的 `/sdcard/MAP/<level>/<tileX>/<tileY>.bin` (无城市层级). 地图瓦片不纳入仓库.
- 地图容器铺满整个屏幕, 按面板宽高裁剪 3x3 个 256x256 瓦片; 箭头固定在视口中心, 地图画布随 GPS 像素坐标平移; 轨迹由 `dp_track` 动态记录, 地图页按当前等级换算并简化后绘制.
- 地图页右侧提供触屏 `+ / -` 按钮和当前等级显示, 默认 17 级, 范围 12..18 级, 单指点击切换; 连续点击按 220 ms 合并重载瓦片. 模拟器鼠标滚轮映射为 encoder, 地图页把等级框放进默认 group 并处于编辑态, 滚轮上/下滚动发送 `LV_KEY_LEFT/RIGHT` 给等级框, 每步放大/缩小一级 (向上放大, 向下缩小), 同样按 220 ms 合并重载. 底部条左侧是 Home 按钮 (`LV_SYMBOL_HOME`), 点击回到 Dialplate, 右侧是速度/里程/时间; 地图本体不响应点击, 不再把任意点击当作返回. 地图页使用与全局一致的 `LOAD_ANIM_OVER_TOP` 500 ms 进入动画.
- 轨迹使用 `dp_track` + `track_store` 动态存储: 18 级像素每移动 2 px 采样一次, 容量按需增长 (默认预算 256 KB), 超出预算后覆盖最旧点; 地图页显示时按当前等级重算并用 `track_simplifier` 简化到 0.75 px 容差, 每次 GPS 位置更新都会重绘轨迹 (缓存键为 store version + level + origin).
- 地图铺满屏幕后, 全屏地图层带 `LV_OBJ_FLAG_USER_1`, 模拟器的圆屏裁剪报告跳过该背景层, 只检查地图上的 UI 控件.
- `utils/map_coord.*` 实现 WGS84 -> GCJ-02 变换和 X-Track `TileSystem` 像素坐标转换, 由 `dp_track` 和地图页共用. 模拟地图默认按 WGS84 解释, 设置 `SIM_MAP_WGS84=0` 可改为 GCJ-02.
- 模拟器默认 GPS 圆轨迹中心设为武汉 (半径 100 m, 90 s 一圈, 约 25.1 km/h), 与默认地图匹配. 地图目录缺失时模拟器仍能启动, 地图页白底显示并记录警告.
- 地图视图采用"锚点定格 + 自动跟随": 进入地图或首次定位时把当前 GPS 像素设为视图锚点 (画布中心), 之后只在锚点像素内移动箭头, 画布不随每个 GPS tick 平移; 当箭头离开以屏幕半径为基准的 30% 死区圆时才把锚点重置到当前位置并请求新一帧瓦片; 缩放时把锚点经纬度换算到新等级像素, 保持视图中心不变.
- `hal_map` 是离线地图的平台接口: 模拟器 `sim/hal/hal_map.c` 读取主机文件, 板侧 `main/hal_map.c` 读取 SD 卡 `/sdcard/MAP`. `hal_map_decode_tile()` 由后台线程调用, 读 `.bin` + LZ4 解压到调用方 RGB565 缓冲; `hal_map_get_tile_path()` 保留原 LVGL 文件路径接口. 板侧 LVGL 仍启用内置 bin 解码器和 CLIB malloc (`CONFIG_LV_USE_LZ4_INTERNAL`, `CONFIG_LV_USE_CLIB_MALLOC`).
- 地图页解码与显示分离: `utils/map_frame.c` 的 `map_frame_loader` 管理双 canvas 缓冲 (每块 `cols*256 x rows*256` RGB565, PSRAM), 通过 `hal_thread.h` 启动后台任务 (`xtrack/hal/hal_thread.h` 定义 `hal_thread_start` / `hal_thread_join` / `hal_thread_delay_ms`, 返回线程句柄; 板侧 `main/hal_thread.c` 封装 FreeRTOS 任务, 模拟器 `sim/hal/hal_thread.c` 封装 pthread; 线程入口返回前发完成信号, `join` 等待信号再释放句柄, 不再轮询已自删的 TCB). UI 线程在进入地图页/切级别/跨瓦片边界时只提交请求 (带代际号, 新请求覆盖旧请求) 并显示旋转加载动画, 旧画面保留; 后台每解 2 张瓦片让出 CPU, 完成后发布整帧, UI 定时器取帧并一次性切换 `lv_image` 源, 渲染回调里不再有 SD 读取和 LZ4 解压. 加载期间旧帧保持在屏 (画布位置和箭头都按当前显示帧的 level 换算, 不会因目标 level 的像素坐标变化而移出屏幕), 旋转动画叠加在旧帧之上, 整帧就绪后才一次切换; 不再出现加载时白底. 加载新帧期间画布仍以当前显示帧的 grid origin 定位, 新帧应用后再按新 origin 重新定位, 轨迹线始终与底图对齐.
- 网格尺寸按 `hal_display_get_info()` 动态计算: `cols = (width-1)/256 + 2`, `rows = (height-1)/256 + 2`; AuraS3 466x466 为 3x3 (9 张), DoerS3 320x240 为 3x2 (6 张), 模拟器同样按 `SIM_WIDTH`/`SIM_HEIGHT` 计算.
- `hal_init()` 先挂载 SD 卡 (`hal_storage_init`) 再初始化地图 (`hal_map_init`). AuraS3 没有 GNSS: 地图页在无有效定位时显示 `SysConfig` 节点的默认位置, 与上游 X-Track 的 `LiveMapModel::GetGPS_Info()` 思路一致; 默认值 (`SYS_CONFIG_DEFAULT_LATITUDE` / `SYS_CONFIG_DEFAULT_LONGITUDE` = 30.5928, 114.3055, 武汉, 与离线地图数据集 `wuhan-level18` 匹配) 定义在 `xtrack/data_proc/dp_sys_config.h`, 页面本身不硬编码坐标. 后续可把该节点接到持久化配置.

### 亮度调节

亮度通过平台无关的 `hal_backlight.h` 访问: `hal_backlight_present()` 报告平台是否有可控背光, `hal_backlight_get_percent()`/`hal_backlight_set_percent()` 读写 0..100 的百分比 (超范围钳制到 100). 板侧 `main/hal_backlight.c` 在 `main.c` 中通过 `hal_backlight_bind_ui(ui)` 绑定打开好的 `bsp_ui_handle_t`, 实现委托给 `bsp_ui_set_backlight()` (Aura 走 CO5300 command `0x51`, DoerS3 走 LEDC PWM). 模拟器 `sim/hal/hal_backlight.c` 仅保存状态并记录日志, `SIM_BRIGHTNESS=<0..100>` 可设定开机亮度 (默认 100). 表盘底部最右侧的太阳图标进入 `Brightness` 页面: 页面只保留一条水平滑动条, 拖动手柄或在轨道上点击/拖动即可实时调光, 百分比同步显示, 点击页面空白处退出页面. 滑条扩大了点击命中区, 方便手指操作. 百分比数字使用 LVGL 自带 Montserrat 字体 (bahnschrift 私有字库不含 `%` 字形). 背光亮度不持久化, 重启后回到 `main.c` 设置的 100%.

### 数值格式化

App 内浮点文本统一使用 C 标准库 `snprintf` 格式化后再调用 `lv_label_set_text`. 原因是板侧 LVGL 使用内置 `sprintf` 且 `LV_USE_FLOAT` 关闭, `lv_label_set_text_fmt` 的 `%f` 不会格式化浮点数而会输出字面字符 `f`; PC 模拟器使用 libc `sprintf`, 因此同一代码在模拟器上看不出这个问题.

### 电源数据

`hal_power_info_t` 用 `valid`, `battery_present`, `usb_present`, `power_state`, `charge_state` 和带 -1 哨兵的电量/电压字段描述 PMU 状态; PMU 温度是芯片温度, 不是电池温度. AuraS3 的 `main/hal_power.c` 映射 `bsp_pmu_status_t`, 没有 PMU 的板保持 `valid=0`. 模拟器 `sim/hal/hal_power.c` 默认运行 100 秒充放电循环, `SIM_POWER_MODE=<charging|done|discharging|no_battery|invalid>` 可固定 UI 验证场景或关闭数据. SystemInfos 的 Battery 卡片显示 Power/Stage/Usage/Voltage/USB/System/PMU Temp 七行, 无效显示 `N/A`; StatusBar 在没有有效电池数据时显示 `--`.

### IMU, 存储与 RTC

- `hal_clock_info_t.valid` 表示时间源有效: AuraS3 从 PCF85063 的 OS 标志得到, 模拟器使用主机系统时间. 无效时 RTC 卡片显示 `N/A`, StatusBar 显示 `--:--`. GPS 数据结构当前没有 UTC 时间字段, GPS 卡片显示 `N/A`, 不借用本机 RTC 时间.
- `hal_imu_info_t` 来自 QMI8658: AuraS3 通过 `bsp_imu_*` 读取加速度 (m/s^2) 和角速度 (rad/s); 模拟器默认生成模拟加速度/角速度/步数, `SIM_IMU_MODE=invalid` 可关闭. 当前 BSP 驱动没有提供 QMI8658 步数计数, 板侧 IMU 卡片的 Step 行显示 `N/A`.
- `hal_mag_info_t` 来自磁力计: AuraS3 和 DoerS3 都没有磁力计, 板侧返回无数据并显示 `N/A`; 模拟器默认生成模拟方向角和 X/Y/Z, `SIM_MAG_MODE=invalid` 可关闭.
- `hal_storage_info_t` 来自 SD 卡: AuraS3 通过 `bsp_sdcard_*` 挂载 `/sdcard` 并读取容量/剩余空间/卡类型; 模拟器读取主机根文件系统 (`HOST`). 未挂载时 Storage 卡片显示 `N/A`.
- System 卡片使用编译期 LVGL 版本/编译器名称和版本/Build 日期和时间, 运行时 SysTick; 左右列严格保持同样行数, Firmware/Project/LVGL/SysTick/Compiler/Version/Build/Time 一一对应.
- SystemInfos 是单页「旋转外圈图标 + 中心详情」结构 (BATTERY, RTC, STORAGE, SYSTEM, GPS, MAG, IMU, SPORT): 8 个图标排列在外圈轨道上 (Battery 默认在顶部 12 点方向), 默认选中 Battery; 点击图标或左右滑动切换当前类别 (循环), 上滑返回主界面. 每次切换时图标只沿圆周移动、图形本身保持正立, 被选中的图标始终旋转到顶部并放大为 52px (矩形 40px) 橙色高亮, 其余图标缩小到 38px (矩形 32px) 并变暗; 旋转动画 240 ms ease-out, 点击图标按最短路径旋转, 动画期间忽略新的切换请求. 旋转期间图标尺寸/颜色/点击热区在切换开始时一次性设定, 每帧只更新图标位置; 选中项始终为大尺寸, 仅图标本体橙色着色 (不再绘制选中外圈边框或圆形底色), 其余固定为小尺寸暗灰; 外圈细灰轨道线保留. 中心只显示当前类别详情, 切换时立即重建中心内容并让主数值做 160 ms 淡入; 主数值白色, 辅助标签更暗. 动画只改动少量图元以避免触发 LVGL 整屏重绘. 中心主视觉为圆环 (电量/可用空间百分比)、大号时间 (RTC + 秒进度条)、文本 (System)、大数字 (GPS 速度/Sport 里程)、罗盘 (MAG) 或姿态球 (IMU), 下方列关键字段; 不再使用 encoder 焦点组、双击退出、纵向滚动或底部页码点. 模型订阅和 1 秒刷新保持不变, 20 ms 定时器驱动圆环旋转/淡入淡出/指针动画; 缺失数据统一显示 `N/A` 或 `--`, 模拟器可通过 `SIM_IMU_MODE=invalid`, `SIM_MAG_MODE=invalid`, `SIM_POWER_MODE=invalid` 验证无效场景. 圆屏与矩形 480x320 模拟器分别使用两套尺寸参数. 切换时选中图标立即变为橙色高亮, 未选中图标变暗 (灰 `#555555`), 中心内容采用 160 ms 淡出 → 重建 → 淡入过渡; 辅助标签使用更暗的灰色以突出白色主数值和橙色单位/强调色.

### LVGL 版本纪律

实测 (2026-09-17): PC 侧 submodule 与板侧 registry 包 (`lvgl/lvgl` 9.5.0) 的 `src/` 源码树逐字节相同, 差异只在打包外围 (`.github`, `CHECKSUMS.json` 等), 不参与编译.

- 升 LVGL 时两侧一起升, 并把 submodule 钉到与 registry 相同的那一个 tag.
- `git describe` 不能当版本依据: LVGL 的 `v9.5.0` 标签不在 master 的祖先链里, submodule 的 `git describe` 会报 `v9.3.0-992-g85aa60d18`, 实际内容就是 9.5.0.

### 主界面与子界面入口

`Dialplate` 是新版圆形主界面: 左侧显示调试信息 (实时时钟与日期, 系统运行时长, GPS 状态, 电池电量), 右侧沿弧线从上到下排列 Welcome 重播, Clock, Map, System Info 四个入口, 底部中央为设置 (齿轮) 入口; 亮度调节收进设置页内, 主界面不再单独放亮度按钮. 从主界面点 Welcome 会 push 一个 Startup 实例重播动画, 播放完成后 pop 回主界面; 开机时 Startup 仍在根位, 播放完成后 replace 到 Dialplate. Clock 页 (`xtrack/pages/clock`) 提供 8 套可切换表盘主题 (minimal, segment, analog, m5_classic, m5_simple, m5_big_number, m5_number_flow, dot_matrix; 均从上游 esp-clock 的 C++ 主题移植为 C): 在 Clock 页左右滑动切换主题 (循环), 向上滑动返回主界面, 不再通过单击退出. 每个主题在 `xtrack/pages/clock/themes/` 独立成模块, 由 `clock_view.c` 管理当前主题和手势, 20 ms 定时器只驱动指针/滚动动画, RTC 数据每秒拉取一次; `Clock` 节点时间字段变化时才更新主题控件. 主题所需字体与图片生成物放在 `xtrack/resource/clock/`, 由 `app_sources.cmake` 的 glob 纳入两端构建. Map 为原 LiveMap 页, System Info 为原 SystemInfos 页. 状态栏 (顶部, 独立于页面栈) 只在主界面响应触摸: 手指在主界面按下即上滑显示 (与是否抬起无关), 按住期间不隐藏, 松开后空闲 3 秒自动上滑隐藏 (显示/隐藏均使用 `BAR_ANIM_TIME` 动画); 点击主界面入口切入子页面时状态栏立即隐藏, 子页面内的触摸不会唤出状态栏, 返回主界面后需要新的按下才重新显示. 开机时 Startup 结束进入主界面会显示一次, 从主界面点 Welcome 重播结束后不再自动显示.

## 5. 资源流水线

`xtrack/assets/` 放图标源文件 (PNG + AI/TTF),`xtrack/assets/convert_images.sh` 调 LVGL 的 `LVGLImage.py` 生成 `xtrack/resource/image/*.c` (ARGB8888).

`xtrack/assets/Welcome.gif` 是开机动画源文件 (428x123, 248 帧, 8.26 s). `tools/convert_welcome_gif.py` 将其合成到黑底, 裁切到可见区 396x97, 量化到 136 色 RGB565 调色板, 编码为帧间稀疏差帧, 再用 LVGL 内置 LZ4 压成单个块, 生成 `xtrack/resource/anim/welcome_anim_resource.c`. 生成物不要手改; 播放器 `welcome_anim.c` 一次解压到内存, 按原始帧时长 (30/40 ms) 逐帧更新 RGB565 画布. 原始 GIF 不参与构建.

- 生成物不要手改: 换图标改 `assets/`, 再重跑脚本.
- 生成文件头部的 `#if defined(LV_LVGL_H_INCLUDE_SIMPLE)` 是生成器模板, PC 和板子两端都能正确解析, 不要动.


### 设置与亮度

主界面底部中央的齿轮入口 (`xtrack/assets/settings.png` -> `settings` 图标) 打开 `Settings` 页; 亮度滑块从主界面独立入口移入该页 (`xtrack/pages/settings/settings_page.c` 复用原来的亮度视图和 `hal_backlight` 接口), 点击滑块外区域返回主界面. 设置入口与右侧四个入口同尺寸 (圆屏按钮 60px、图标 36px; 矩形按钮 48px、图标 36px); `settings` 与 `brightness` 资源均由用户提供的 256x256 PNG 直接生成 36x36 原生 ARGB8888 图标, 在 60px 按钮内 1:1 显示、不再运行时缩放; 旧的 24x24 `brightness_simple.png` 不再作为主界面入口使用. 板端编译优化为 `CONFIG_COMPILER_OPTIMIZATION_PERF` (-O2), 指令缓存 32KB, 数据缓存 64KB/64B 行.


### 图标素材命名

图标源 PNG 使用英文文件名: `storage.png`(SD 存储)、`satellite.png`(状态栏卫星)、`map_location.png`(地图定位)、`settings.png`(设置)、`compass.png`(指南针)、`battery_info.png`(电池信息)、`bicycle.png`(自行车)、`brightness.png`(亮度)、`clock.png`(时钟)、`gyroscope.png`(陀螺仪)、`system_info.png`(系统信息)、`start.png`/`pause.png`/`stop.png`(播放控制)、`battery.png`(状态栏横向电池)。转换规则统一为"完整源画布等比缩放到目标框": 不裁切透明留白、不拉伸, 主界面/SystemInfo 图标 FIT 36x36 生成原生 ARGB8888 (带透明留白的图标轮廓自然变小, 例如指南针/电池信息/自行车/陀螺仪/系统信息); `satellite` FIT 18x18 得到 18x17; `battery` 从 436x256 源图 FIT 36x36 得到 36x21 横向图标。`start` 是双色图(灰圆底 + 白色三角), 用亮度*alpha 编码为灰度墨迹遮罩, 使其重着色后仍保留三角与圆底的对比; `pause`/`stop` 自带圆底/圆环, 与其他线稿一样使用 alpha 遮罩。旧的 `时间.png`/`闹钟.png`/`time_info`/`alarm` 资源已删除, 主界面时钟、SystemInfo RTC、LiveMap 时间行统一使用 `clock` 图标; `clock` 不再与 `time_info` 混用。状态栏已移除 SD 卡图标, 仅保留卫星 + 数量、时间、横向电池(电量从左向右填充, 充电时水平填充并闪烁) ; 资源池不含 `sd_card` 条目。
