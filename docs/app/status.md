# xtrack 当前状态

本文档只记录 App 层的进度面: 已完成, 已知限制和下一步. 结构和边界见 `docs/app/design.md`;BSP 进度见 `docs/bsp/status.md`.

## 已完成

- 并入本仓库 (subtree 保留完整历史), 布局定案: `xtrack/` (App 层) + `sim/` (PC 后端) + `main/` (板侧后端);`components/` 只保留 `bsp` 和 `shell`.
- PC 模拟器可编可跑: LVGL 9.5.0 (submodule `85aa60d`) + SDL2,默认 466x466 圆屏;`SIM_WIDTH` / `SIM_HEIGHT` / `SIM_ROUND` 可切到 480x320 或 320x240 矩形面板.
- root 工程 `idf.py build` 通过: App 层以 IDF 组件 `xtrack` 编入.
- AuraS3 板侧接入: `main/` 通过 `bsp_ui_open()` / `bsp_ui_process()` 运行 xtrack;板侧 HAL 提供 display 几何, RTC, 完整的 PMU 电池/充电/VBUS/系统电压/PMU 温度状态, IMU 采样和 SD 卡信息, GPS 为无效 stub. 已烧录到 AuraS3, 串口日志确认 QMI8658 初始化, SD 挂载到 `/sdcard`, 启动页切换到表盘页, 未出现初始化错误.
- 显示对齐上游 X-Track:引入与上游同源的 `bahnschrift_13/17/32/65` 和 `agencyb_36` 字库;表盘,启动页,地图页和系统信息页的图标,字体,配色,数据格式和入场动画与上游一致;`SportStatus` 节点统一计算速度,平均速度,里程,时间和卡路里,表盘/地图/系统信息页共用同一份数据.
- AuraS3 466x466 圆屏布局:表盘,系统信息,地图和状态栏按 `hal_display_info_t.safe_width/safe_height` 布局;系统信息页在安全区内滚动;模拟器启用圆屏遮罩,检查可见叶子对象的边界不超出圆形区域.
- 模拟器验证通道:`sim/main.c` 支持 `SIM_SHOT=/path.ppm` + `SIM_SHOT_DELAY=<ms>` 导出一帧并打印圆屏内容检查结果,`SIM_FPS=1` 打印 LVGL 实际渲染帧间隔和渲染耗时,`SIM_PERF=1` 显示 LVGL 性能/内存监视器.
- 466x466 圆屏字号与布局:圆屏使用更大的 `bahnschrift_18/22/44/90` 和 `agencyb_50` 字库, 覆盖表盘,状态栏,地图,系统信息和启动页;表盘速度面板改为整体居中布局. 矩形屏仍使用上游原字号.
- GPS 数据链和计算验证: `dp_gps.c` 只从 `hal_gps_get_info()` 取数;模拟器默认生成圆轨迹,`SIM_GPS_FILE=<csv 或 gpx>` 可回放固定数据;`sport_status_calc` 抽为纯计算. `tests/sport_status/run.sh` 跑主机单测,上游 TinyGPS++/`DP_SportStatus` 公式对账(逐字段一致)和 `SIM_REPLAY_OUT` 回放断言(含信号中断和 GPX).
- App 字体开关已对齐两侧 (`sdkconfig.defaults` 开 12/16/18/32/48,`sim/lv_conf.h` 同时开启 12/14/16/20/24/28/32/48);应用私有字库随源码编译,不依赖 LVGL Kconfig.
- GPS 纯组件: 新增流式 NMEA 解析 (`nmea_parser`), 有效性/卫星状态过滤 (`gps_filter`), 动态轨迹存储 (`track_store`) 和在线轨迹简化 (`track_simplifier`);四者均有独立主机单测, 用 `tests/run_all.sh` 运行.
- 电源详情: Power HAL 增加有效标志, 电池/VBUS 存在标志, 电源状态, 充电阶段, 电量/电池电压/系统电压/VBUS 电压和 PMU 温度; Aura 从 BSP PMU 读取. SystemInfos 的 Battery 卡片显示 7 行详情, StatusBar 在数据无效或无电池时显示 `--`; 模拟器新增 `SIM_POWER_MODE` 固定场景, 默认运行充放电循环.
- SystemInfos 真实数据: RTC 有效标志来自 BSP RTC OS flag, IMU 从 QMI8658 读取真实加速度/角速度, Storage 从 SD 卡挂载状态/容量/剩余空间/类型读取; MAG 没有硬件显示 `N/A`; SystemInfos 各卡片数据缺失统一显示 `N/A`, 不再使用随机数或占位数据. 模拟器默认提供 IMU/MAG/电池假数据用于 UI 验证, 可通过对应 `SIM_*_MODE=invalid` 切回无数据, 存储显示主机根文件系统.
- 修复板侧浮点显示: 板侧 LVGL 使用内置 `sprintf` 且未启用 `LV_USE_FLOAT`, `lv_label_set_text_fmt` 的 `%f` 会输出字面 `f`; 表盘和地图页改为用 C 标准库 `snprintf` 格式化浮点文本后再设置 label.
- 地图页状态栏使用 `STATUS_BAR_STYLE_BLACK` (196px 宽、radius 10 的圆角矩形, 半透明黑底白字 + 1px 白色描边, 底色 `LV_OPA_30`), 移除 `LIGHT` 样式和顶部渐变遮罩; 地图容器铺满屏幕, 底部 Home 与速度/里程/时间合并为一条半透明黑色胶囊 (Home 在左, HUD 在右, 中间竖线分隔, 底色 `LV_OPA_30` + 1px 白色描边, 底部下移到 bezel/2), 白色文字和图标. 表盘页和系统信息页使用 `STATUS_BAR_STYLE_TRANSP` (系统信息页黑底, 状态栏直接融入背景, 不加圆角矩形).
- 地图页支持触屏缩放: 右侧 `+ / -` 按钮和当前等级显示, 默认 17 级, 范围 12..18 级, 连续点击按 220 ms 合并重载瓦片; 模拟器鼠标滚轮上下滚动同样切换等级 (向上放大、向下缩小, 每步一级, 12..18 钳制). 底部条左侧 Home 按钮 (`LV_SYMBOL_HOME`) 通过 `pm_pop()` 回到 Dialplate, 替代左上角返回箭头和页面任意点击返回. 地图页恢复 `LOAD_ANIM_OVER_TOP` 500 ms 进入动画; 全屏地图和顶部黑色胶囊在滑动时不再出现黑底、`LOADING...` 或半页地图中间态 (原因是此前 `LIGHT` 顶部白色渐变遮罩与全屏地图叠加, 现已移除该遮罩).
- 动态轨迹: `dp_track` 节点订阅 GPS 并每 100 ms 采样, 写入 `track_store` (18 级像素, 2 px 距离阈值, 动态数组按需扩容, 默认 256 KB 上限, 超限覆盖最旧点); 地图页按当前等级重算并用 `track_simplifier` (0.75 px 容差) 简化, 不再使用固定 1024 点环形数组. `track_simplifier` 参考线固定为上次输出锚点到建立参考线的点, 曲线轨迹不再塌缩成少数折点 (新增主机单测 `curved_track_keeps_arc`).
- PC 模拟器和 AuraS3 共用的离线地图: `hal_map` 平台接口和 `map_coord` 坐标转换; 瓦片为 LVGL 二进制 `.bin` (RGB565 + LZ4), 由 `tools/convert_map_png_to_bin.py` (原地) / `tools/convert_map_tiles.py` (指定目录) 从 PNG 转换而来 (格式和用法见 `docs/app/map-tiles.md`), 目录为 `<root>/<level>/<tileX>/<tileY>.bin`, 不纳入仓库. 模拟器默认从 `map/wuhan-level18` 读取, 支持 `SIM_MAP_DIR` 和 `SIM_MAP_WGS84`, 默认按 WGS84 处理, GCJ-02 可通过 `SIM_MAP_WGS84=0` 启用; 模拟器 GPS 默认圆轨迹中心改为武汉. AuraS3 侧 `main/hal_map.c` 读取 SD 卡 `/sdcard/MAP/<level>/<tileX>/<tileY>.bin` (由 `map_frame_loader` 后台解码, 不再走 LVGL 文件解码); 无有效 GNSS 时地图页显示 `SysConfig` 节点的默认位置 (与上游 X-Track 一致). 地图目录不存在时白底降级.

- 亮度调节: 新增 `hal_backlight.h` 平台接口; `main/hal_backlight.c` 对接 `bsp_ui_set_backlight` 真实背光, `sim/hal/hal_backlight.c` 保存模拟亮度 (`SIM_BRIGHTNESS`); 新增 `Brightness` 页面 (单条水平滑动条实时调光, 整条轨道可点击/拖动) 和表盘太阳图标入口. 亮度不持久化, 重启后为 100%.

## 已知限制

- 板侧只接入了 AuraS3: 显示, RTC, IMU, PMU 电源/电池状态和 SD 卡已接 BSP; DoerS3 尚未接入和验证. AuraS3 的 GNSS HAL 返回无定位, 触摸点击和真机观感待人工确认. PMU 温度是 AXP2101 芯片温度, 不是电池温度; 电池 NTC 未读取. 当前 BSP 驱动没有提供 QMI8658 步数计数, IMU 的 Step 行显示 `N/A`.
- 板侧 GNSS 尚未接入: AuraS3 没有 GNSS 硬件, `main/hal_gps.c` 返回无定位; DoerS3 的真机 GNSS 解析和 NMEA 喂给 HAL 的方式待定案. PC 端模拟数据来自 `sim/hal/hal_gps.c` 的圆轨迹或 `SIM_GPS_FILE` 回放.
- `nmea_parser`、`gps_filter` 尚未接入 `dp_gps.c`; 轨迹已接入 `dp_track` + `track_store`, 页面显示使用 `track_simplifier`. 轨迹只在内存中保存, 尚未写入 SD 卡/GPX, 也没有开始/停止/清空轨迹的记录控制.
- 离线地图: 模拟器和 AuraS3 共用 `.bin` 管线; 地图页使用 `map_frame_loader` 后台解码 + 双 canvas 缓冲, 加载期间显示旋转动画并保留旧画面, 整帧完成后一次性切换; 网格按显示几何动态计算 (AuraS3 3x3, DoerS3 3x2), 支持进入、切级和跨瓦片平移; 动态轨迹在每次定位更新时重绘 (简化容差 0.75 px), 加载新帧期间画布按当前显示帧 origin 定位. `hal_thread.h` 提供带句柄的 `hal_thread_start` / `hal_thread_join` / `hal_thread_delay_ms`. 新增 `SysConfig` DataProc 节点 (默认位置 30.5928/114.3055 武汉, 匹配 wuhan-level18 地图数据集), 地图页不再硬编码默认坐标. 板侧地图源路径固定为 `/sdcard/MAP`, 地图路径设置和拖动地图未实现; 双指捏合需要 BSP/UI 多点触控支持, 当前只提供单指 `+ / -` 缩放; 地图数据放在 SD 卡或本地 `map/`, 不纳入版本库. AuraS3 无 GNSS 硬件, 真机只能显示默认中心位置, 真实定位需等 DoerS3 或外接 GNSS. 地图视图为锚点定格 + 自动跟随 (箭头离开中心 30% 半径死区才重新居中), 不随每个 GPS tick 抖动. 加载新帧/切级时旧地图保留并在其上叠加旋转 spinner (首次进入无旧帧时白底 + spinner), 加载完成后一次性切换; 不加深色蒙版, 避免大面积重绘与屏幕刷新抢时序导致撕裂.
- 计算对齐上游 X-Track: 球面距离公式(地球半径 6371009 m, 度数转弧度常量与上游 ArduinoAPI 相同), 时间/距离/卡路里累计顺序也一致. 体重固定 65 kg; `total` 与 `single` 在同一次运行中同步累加, 没有上游的掉电存储和复位.
- 输入模型: PC 是鼠标拖动 + 滚轮 (滚轮映射成 encoder 做组内焦点导航), 板子是电容触摸, 没有编码器;拖动返回 (`pm_root_enable_drag()`) 目前没有任何页面启用, 阈值和轴向待实测定案 (轴向由全局动画方向推出, 当前是纵向).
- 模拟器 `SIM_FPS` 的帧间隔包含静态界面空闲期:页面稳定后只有 1 秒时钟/状态更新时渲染帧率会自然降到约 1 fps,动画期间为 50 fps 上限;这不是丢帧.
- `sim/main.c` 的圆形遮罩,截图和 FPS 通道是验证工具, 不是产品功能;板侧接入后保留用于回归.

## 下一步

1. DoerS3 板侧接入: 用同一套 `main/` 入口和板侧 HAL, 重点接 GNSS NMEA 数据链路;接入后用 `SIM_GPS_FILE` 同一批场景在真机复跑.
2. 板侧 GPS HAL 实现和 NMEA 数据链定案 (DoerS3).
3. 真机触摸验证和拖动返回阈值定案.
4. 根据真机实测调整 LVGL 刷新周期和圆屏安全区参数.

## 验证命令

```sh
# 全部纯组件主机测试 (无图形环境)
tests/run_all.sh

# 单个组件测试
tests/nmea_parser/run.sh
tests/gps_filter/run.sh
tests/track_simplifier/run.sh
tests/track_store/run.sh
tests/map_coord/run.sh

# 主机单测 + 上游公式对账 + 回放断言 (无图形环境)
tests/sport_status/run.sh

# 只看公式对账
tests/sport_status/build/calc_dump tests/sport_status/fixtures/updates.csv
tests/sport_status/build/upstream_reference tests/sport_status/fixtures/updates.csv

# 无窗口端到端回放, 输出 SportStatus 历史和表盘页标签
SIM_GPS_FILE=tests/sport_status/fixtures/steady_5s.csv \
SIM_REPLAY_OUT=/tmp/replay.csv SIM_REPLAY_UI_OUT=/tmp/labels.txt \
SIM_REPLAY_MS=6000 ./sim/build/lvgl-sim
```

回放模式使用虚拟 LVGL 时钟,不打开 SDL 窗口;CSV 列格式见 `sim/hal/hal_gps.c` 文件头.
