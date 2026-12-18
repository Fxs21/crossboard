# BSP 错误契约

本文定义每个 public API 的失败路径与期望返回值. 实现必须与本文一致.

---

## 1. 通用规则

按优先级从高到低:

| 规则 | 条件 | 返回 |
|---|---|---|
| **R1** | 指针参数为 NULL | `ESP_ERR_INVALID_ARG` |
| **R2** | 未 open 的 handle / 重复 open | `ESP_ERR_INVALID_STATE` |
| **R3** | 设备 `present == false` | `ESP_ERR_NOT_SUPPORTED` |
| **R4** | 数值越界 | `ESP_ERR_INVALID_ARG`, 且不修改任何状态 |
| **R5** | 任何失败 | `*handle_out` 置 NULL |

**优先级 R1 > R2 > R3**: 参数错误永远先于能力/状态错误报告.

R5 有位置要求: `*handle_out = NULL` 必须写在 R2 状态检查**之前**, 即

```c
esp_err_t bsp_xxx_open(bsp_xxx_handle_t *handle_out)
{
    ESP_RETURN_ON_FALSE(handle_out != NULL, ESP_ERR_INVALID_ARG, ...);  // R1
    *handle_out = NULL;                                                 // R5
    ESP_RETURN_ON_FALSE(!s_xxx_open, ESP_ERR_INVALID_STATE, ...);       // R2
```

写成 R2 之后再清空, 重复 `open()` 时出参就保留着上一次的旧值, 调用者拿到
错误码同时拿到一个看起来有效的句柄. 这个顺序错误不会触发编译器警告, 只能
靠约定守住.

这条规则的实际意义:

```c
// DoerS3 没有 RTC (present=false)
bsp_rtc_open(NULL);        // → INVALID_ARG    (R1 优先, 不是 NOT_SUPPORTED)
bsp_rtc_open(&h);          // → NOT_SUPPORTED  (参数合法, 硬件缺失)

// 已 open 的 IMU 再 open
bsp_imu_open(NULL);        // → INVALID_ARG    (R1 优先, 不是 INVALID_STATE)
bsp_imu_open(&h);          // → INVALID_STATE  (参数合法, 状态冲突)
```

---

## 2. 逐模块契约

格式: `触发条件 → 期望返回`.

### bsp_board

```c
const bsp_board_info_t *bsp_board_get_info(void);
```
- 永不返回 NULL
- 返回的 `name` 非 NULL 且非空

---

### bsp_i2c

```c
esp_err_t bsp_i2c_acquire(i2c_master_bus_handle_t *bus_out);
```
- `bus_out == NULL` → `INVALID_ARG`
- 正常 → `OK`, `*bus_out` 非 NULL

```c
esp_err_t bsp_i2c_release(void);
```
- 未 acquire 就 release → `INVALID_STATE`
- acquire 两次后 release 一次 → 仍需再 release (引用计数)

```c
esp_err_t bsp_i2c_probe(i2c_master_bus_handle_t bus, uint16_t addr, uint32_t timeout_ms);
```
- `bus == NULL` → `INVALID_ARG`
- 地址无设备 → `ESP_ERR_NOT_FOUND` 或 `ESP_ERR_TIMEOUT` (L2 验证)
- `addr > 0x7F` → `INVALID_ARG`

```c
esp_err_t bsp_i2c_scan(i2c_master_bus_handle_t bus, uint8_t *addrs, size_t cap, size_t *num_out);
```
- 任一指针 NULL → `INVALID_ARG`
- `cap == 0` → `INVALID_ARG`
- 结果超出 `cap` → 截断且 `*num_out <= cap`

---

### bsp_imu

```c
esp_err_t bsp_imu_open(bsp_imu_handle_t *handle_out);
```
- `handle_out == NULL` → `INVALID_ARG`
- 已 open → `INVALID_STATE`
- `present == false` → `NOT_SUPPORTED`
- 失败时 `*handle_out == NULL`
- 正常 → `OK`, `*handle_out` 非 NULL

```c
esp_err_t bsp_imu_close(bsp_imu_handle_t handle);
```
- `handle == NULL` → `INVALID_ARG`
- 正常 → `OK`, 可再次 open (handle 可重用)

```c
esp_err_t bsp_imu_read(bsp_imu_handle_t handle, bsp_imu_data_t *data_out);
```
- `handle == NULL` → `INVALID_ARG`
- `data_out == NULL` → `INVALID_ARG`

```c
esp_err_t bsp_imu_is_data_ready(bsp_imu_handle_t handle, bool *ready_out);
```
- `handle`/`ready_out` NULL → `INVALID_ARG`

---

### bsp_sdcard

```c
esp_err_t bsp_sdcard_open(bsp_sdcard_handle_t *handle_out);
```
- `handle_out == NULL` → `INVALID_ARG`
- 已 open → `INVALID_STATE`

```c
esp_err_t bsp_sdcard_mount(bsp_sdcard_handle_t handle, const char *mount_point);
```
- 任一 NULL → `INVALID_ARG`
- 已 mount → `INVALID_STATE`
- `mount_point` 不以 `/` 开头 → `INVALID_ARG`
- 空字符串 → `INVALID_ARG`

```c
esp_err_t bsp_sdcard_get_info(bsp_sdcard_handle_t handle, bsp_sdcard_info_t *info_out);
```
- 未 mount → 返回 `OK` 且 `info_out->mounted == false`

```c
esp_err_t bsp_sdcard_close(bsp_sdcard_handle_t handle);
```
- 已 mount 时 close → 自动 unmount

---

### bsp_display

```c
esp_err_t bsp_display_open(bsp_display_handle_t *handle_out);
```
- `handle_out == NULL` → `INVALID_ARG`
- 已 open (或 ui 已持有时)→ `INVALID_STATE`
- `present == false` → `NOT_SUPPORTED`

```c
const bsp_display_desc_t *bsp_display_get_desc(void);
```
- 永不返回 NULL, 静态描述符

```c
esp_err_t bsp_display_set_done_cb(bsp_display_handle_t handle,..);
```
- `handle == NULL` → `INVALID_ARG`

```c
esp_err_t bsp_display_write(bsp_display_handle_t handle, const void *data, size_t size);
```
- `handle == NULL` → `INVALID_ARG`
- `data == NULL` → `INVALID_ARG`
- `size == 0` → `INVALID_ARG`
- `data` 必须在 done 回调触发前保持有效 (异步语义)

---

### bsp_touch

```c
esp_err_t bsp_touch_read(bsp_touch_handle_t handle, bsp_touch_point_t *points,
                         size_t points_capacity, size_t *points_num);
```
- 4 个参数任一 NULL → `INVALID_ARG`
- `points_capacity == 0` → `INVALID_ARG`
- 正常 → `OK`, `*points_num <= points_capacity`

---

### bsp_backlight

```c
esp_err_t bsp_backlight_set_percent(bsp_backlight_handle_t handle, int percent);
```
- `handle == NULL` → `INVALID_ARG`
- `percent < 0` → 钳位到 0 并返回 `OK` (或 `INVALID_ARG`, 见下注)
- `percent > 100` → 钳位到 100 并返回 `OK`

> **注**: 当前实现是钳位 (`bsp_backlight.h` 未声明为错误). 契约取"钳位 + OK",
> 由 `backlight: percent round-trip and clamp` 用例验证.

---

### bsp_key

```c
esp_err_t bsp_key_is_pressed(bsp_key_handle_t handle, bool *pressed_out);
```
- 任一 NULL → `INVALID_ARG`
- 只承诺瞬时电平, 不做去抖

---

### bsp_audio

```c
esp_err_t bsp_audio_open(bsp_audio_handle_t *handle_out, const bsp_audio_config_t *config);
```
- 任一 NULL → `INVALID_ARG`
- 已 open → `INVALID_STATE`
- `record_channels` 非三种合法 mask → `NOT_SUPPORTED`
- `sample_rate` 非标准集 → `NOT_SUPPORTED`

```c
esp_err_t bsp_audio_play_write(bsp_audio_handle_t handle, const void *data,
                               size_t len, size_t *written_out, uint32_t timeout_ms);
```
- `handle`/`data` NULL → `INVALID_ARG`
- `len == 0` → `INVALID_ARG`
- `written_out` 可为 NULL (不需要回报时)

---

### bsp_ui

```c
esp_err_t bsp_ui_open(bsp_ui_handle_t *handle_out);
```
- `handle_out == NULL` → `INVALID_ARG`
- 已 open (或 display 已被直接 open)→ `INVALID_STATE`

```c
esp_err_t bsp_ui_process(bsp_ui_handle_t handle, uint32_t *delay_ms_out);
```
- 任一 NULL → `INVALID_ARG`

---

### bsp_pmu

```c
esp_err_t bsp_pmu_get_status(bsp_pmu_handle_t handle, bsp_pmu_status_t *status_out);
```
- 任一 NULL → `INVALID_ARG`
- `present == false` → `NOT_SUPPORTED`

```c
esp_err_t bsp_pmu_get_events(bsp_pmu_handle_t handle, bsp_pmu_event_t *events_out, bool clear);
```
- `handle`/`events_out` NULL → `INVALID_ARG`
- `clear=true` 消费本次返回的 latch; `clear=false` 不消费

```c
esp_err_t bsp_pmu_power_off(bsp_pmu_handle_t handle);
```
- `handle == NULL` → `INVALID_ARG`
- 成功调用后**可能不返回** (系统断电)

---

### bsp_rtc

```c
esp_err_t bsp_rtc_get_time(bsp_rtc_handle_t rtc, bsp_rtc_time_t *time_out, bool *valid_out);
```
- 3 个参数任一 NULL → `INVALID_ARG`
- `present == false` → `NOT_SUPPORTED`

```c
esp_err_t bsp_rtc_set_time(bsp_rtc_handle_t rtc, const bsp_rtc_time_t *time);
```
- 任一 NULL → `INVALID_ARG`
- 字段越界 (如 month=13)→ `INVALID_ARG`, 且不写芯片

---

### bsp_camera

```c
esp_err_t bsp_camera_capture(bsp_camera_handle_t handle, bsp_camera_frame_t *frame_out);
```
- 任一 NULL → `INVALID_ARG`
- `present == false` → `NOT_SUPPORTED`

---

### bsp_gnss

```c
esp_err_t bsp_gnss_read(bsp_gnss_handle_t handle, void *buf, size_t len,
                        size_t *read_out, uint32_t timeout_ms);
```
- `handle`/`buf` NULL → `INVALID_ARG`
- `len == 0` → `INVALID_ARG`
- 超时且无数据 → `ESP_ERR_TIMEOUT`

---

## 3. 这些契约怎么验证

契约本身是 BSP 的实现约束, 不是测试清单. 验证它们的方式分三类:

- **参数与状态机** (R1/R2/R5): 纯代码行为, 不依赖硬件. 需要回归时可以在
  任意一块板上用一个临时 app 遍调一遍, 不需要专门的测试工程.
- **数值越界** (R4): 部分需要真实器件响应才能确认"确实没写进芯片".
- **物理可观察行为**: 只能靠人看/听/摸, 做不进自动判据.

`examples/` 下的示例演示的是正常路径; 错误路径的约定以本文为准.

新增 public API 时, 应在本文补上它的失败路径, 并确认实现符合 R1-R5 的优先级.
