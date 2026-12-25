# BSP 能力矩阵

本文是 BSP 支持和 public API 的唯一出处. API 语义见 `docs/bsp/design.md`;音频见 `docs/bsp/audio.md`;进度见 `docs/bsp/status.md`;硬件事实见各板 truth table.

## 1. 双板能力对照

| 能力 | public API | DoerS3 | AuraS3 |
|---|---|---|---|
| board 信息 | `bsp_board_get_info()` | 支持 | 支持 |
| display | `bsp_display_*` | 支持 | 支持 |
| UI (LVGL) | `bsp_ui_*` | 支持 | 支持 |
| touch | `bsp_touch_*` | 支持 | 支持 |
| backlight | `bsp_backlight_*` | 支持 | 支持 |
| key (BOOT) | `bsp_key_*` | 支持 | 待确认 |
| sdcard | `bsp_sdcard_*` | 支持 | 支持 |
| imu | `bsp_imu_*` | 支持 | 支持 |
| audio 播放/录音 | `bsp_audio_*` | 支持 | 支持 |
| audio full-duplex | `bsp_audio_*` | 不支持 | 支持 |
| gnss | `bsp_gnss_*` | 支持 | 不支持 |
| camera | `bsp_camera_*` | 支持 (需 `CONFIG_BSP_ENABLE_CAMERA=y`) | 不支持 |
| pmu | `bsp_pmu_*` | 不支持 | 支持 |
| rtc | `bsp_rtc_*` | 不支持 | 支持 |
| i2c 诊断 | `bsp_i2c_acquire` / `probe` / `scan` | 支持 | 支持 |

能力判断统一走 `desc`:

- 每个外设有 `bsp_xxx_get_desc()`, 返回板级静态描述, 含 `present`; display 同样如此.
- `present=false` 的板子, `bsp_xxx_open()` 返回 `ESP_ERR_NOT_SUPPORTED`, 不返回半初始化 handle.
- app 不应用 `#ifdef` 或 Kconfig 判断板子, 按 `present` 分支.

## 2. public API 一览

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
