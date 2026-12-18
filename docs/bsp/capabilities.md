# BSP 能力矩阵

本文是 BSP 对外承诺的唯一出处: 两块板支持什么,以及 app 可以用哪些 public API. API 语义和分层见 `docs/bsp/design.md`;进度见 `docs/bsp/status.md`;硬件事实见各板 truth table.

## 1. 双板能力对照

| 能力 | public API | DoerS3 | AuraS3 |
|---|---|---|---|
| board 信息 | `bsp_board_get_info()` | DoerS3 | AuraS3 |
| display | `bsp_display_*` | ST7789,SPI,`320x240` 横屏 | CO5300,QSPI,`466x466` |
| UI (LVGL) | `bsp_ui_*` | 已接入 | 已接入 |
| touch | `bsp_touch_*` | FT6336,`0x38` | CST9217,`0x5A` |
| backlight | `bsp_backlight_*` | LEDC,`GPIO42` | 面板亮度寄存器 `0x51` |
| key (BOOT) | `bsp_key_*` | `GPIO0`,按下为低 | `GPIO0` (Key1),按下为低 (硬件待确认) |
| sdcard | `bsp_sdcard_*` | 1-bit SDMMC + FAT | 1-bit SDMMC + FAT |
| imu | `bsp_imu_*` | QMI8658,`0x6A` | QMI8658,`0x6B`,fallback `0x6A` |
| audio | `bsp_audio_*` | ES8311 `0x18` + ES7210 `0x41` | ES8311 `0x18` + ES7210 `0x40` |
| gnss | `bsp_gnss_*` | MAX-M10S,UART1,`38400` | 硬件不支持,返回 `ESP_ERR_NOT_SUPPORTED` |
| camera | `bsp_camera_*` | GC0308 DVP,需 `CONFIG_BSP_ENABLE_CAMERA=y` | 硬件不支持,返回 `ESP_ERR_NOT_SUPPORTED` |
| pmu | `bsp_pmu_*` | 硬件不支持,返回 `ESP_ERR_NOT_SUPPORTED` | AXP2101 `0x34`,状态/事件/软件关机 |
| rtc | `bsp_rtc_*` | 硬件不支持,返回 `ESP_ERR_NOT_SUPPORTED` | PCF85063ATL `0x51`,读写时间 |
| i2c 诊断 | `bsp_i2c_acquire/probe/scan` | I2C0,SDA `GPIO1`,SCL `GPIO2` | I2C1,SDA `GPIO15`,SCL `GPIO14` |

能力判断统一走 `desc`:

- 每个外设有 `bsp_xxx_get_desc()`, 返回板级静态描述, 含 `present`; display 同样如此.
- `present=false` 的板子, `bsp_xxx_open()` 返回 `ESP_ERR_NOT_SUPPORTED`, 不返回半初始化 handle.
- app 不应用 `#ifdef` 或 Kconfig 判断板子, 按 `present` 分支.

## 2. 语义边界

### Display / UI

- `bsp_display_write()` 发送 board-native pixel byte stream, 异步完成; `data` 要有效到 done 回调触发.
- DoerS3 ST7789 为 little-endian RGB565; AuraS3 CO5300 为 high-byte-first, dirty area 由 board port 做 2 像素 rounder.
- UI 只有 LVGL; `bsp_ui_open()` 组合 display/touch/backlight, 与直接持有 display 互斥.
- AuraS3 TE wait 默认关闭, 研究记录见 `docs/hw/auras3-display-te.md`.

### Key

- `bsp_key` 覆盖 GPIO 直连用户键; 当前两板都是 BOOT 键 (`GPIO0`, 按下为低).
- `bsp_key_is_pressed()` 只返回瞬时电平, 不去抖, 不提供事件/中断.
- AuraS3 `KEY2` 的电源键事件在 `bsp_pmu` 里.

### Audio

- `bsp_audio_open()` 建立一个会话; 播放和录音是会话内两条独立流, 可同时运行.
- 录音 mask 只接受 `0`, `MIC1|MIC2`, `MIC1|MIC2|LOOPBACK`; 位序和用法见 `docs/bsp/audio.md`.
- `LOOPBACK` 是 ES8311 模拟输出回采到 ES7210 `MIC3`, 不是板载麦克风; BSP 不做 AEC.
- 采样率 8000..48000 Hz 标准集; 音量 0..100%; 播放单声道.
- AuraS3 full-duplex/回采已验证; DoerS3 已对齐但 `supports_full_duplex=false`.

### PMU (AuraS3)

- `get_status` / `get_events` 提供 VBUS,电池,充电,电压,温度和已映射事件.
- `open` 固定使能 ADC/fuel gauge/IRQ; 事件是 latch, 由 app 轮询 `get_events(clear=true)`, BSP 不提供回调或后台任务.
- `power_off()` 写 `REG10H[0]` 断电; USB / USB+电池 / 仅电池均已验证, 关机后短按 `KEY2` 开机.
- 不暴露 raw register/TCA9554 raw 电平; 充电参数和 rail control 不开放.
- AuraS3 TS 引脚有 10K NTC; BSP 不读取电池温度, 只关闭 TS ADC 测量通道.

### GNSS / RTC / Camera

- GNSS 只承诺 UART 原始字节流; AuraS3 硬件不支持.
- RTC 只承诺读写时间和 OS 丢时标志; 固定 24H, 不做 alarm/CLKOUT; AuraS3 `RTC_INT` 无 SoC 中断线.
- Camera 只承诺单帧 `open -> capture -> release_frame -> close`; AuraS3 硬件不支持.

## 3. public API 一览

头文件都在 `components/bsp/include/` 下.

| 头文件 | API |
|---|---|
| `bsp_board.h` | `bsp_board_get_info()` |
| `bsp_display.h` | `bsp_display_get_desc` / `open` / `close` / `set_done_cb` / `write` |
| `bsp_ui.h` | `open` / `process` / `set_backlight` / `close` / `get_lvgl_display` / `get_lvgl_indev` |
| `bsp_touch.h` | `get_desc` / `open` / `close` / `read` |
| `bsp_backlight.h` | `get_desc` / `open` / `close` / `set_percent` / `get_percent` |
| `bsp_key.h` | `get_desc` / `open` / `close` / `is_pressed` |
| `bsp_sdcard.h` | `get_desc` / `open` / `close` / `mount` / `unmount` / `get_mount_point` / `get_info` / `get_fs_info` |
| `bsp_imu.h` | `get_desc` / `open` / `close` / `read` / `is_data_ready` |
| `bsp_audio.h` | `get_desc` / `default_config` / `open` / `close`, `play_*`, `record_*` |
| `bsp_gnss.h` | `get_desc` / `open` / `close` / `read` |
| `bsp_camera.h` | `get_desc` / `open` / `close` / `capture` / `release_frame` |
| `bsp_pmu.h` | `get_desc` / `open` / `close` / `get_status` / `get_events` / `power_off` |
| `bsp_rtc.h` | `get_desc` / `open` / `close` / `get_time` / `set_time` |
| `bsp_i2c.h` | `acquire` / `release` / `probe` / `scan` |

## 4. 明确不做

- 不做 runtime board detect,不做 `boarddb`,不做通用 `bsp_hal_*`; app 按 `present` 分支.
- 不把 Kconfig 变成板级配置表: 只选 board 和 `CONFIG_BSP_ENABLE_CAMERA`.
- 不做 app 生命周期, 事件循环或 task 管理.
