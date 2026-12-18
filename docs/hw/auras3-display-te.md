# AuraS3 Display TE 防撕裂记录

AuraS3 的 CO5300 AMOLED TE 信号接到 ESP32-S3 `GPIO13`. 当前 BSP 保留硬件宏 `AURAS3_LCD_TE` 和 init 表中的 TEON (`0x35,0x00`) 作为板级事实, 默认 flush 路径不启用 TE wait.

## 结论

TE 防撕裂的关键不是"等到 TE", 而是 TE 之后尽快开始写屏.

```text
render / rgb565 swap / prepare buffer
wait TE
write pixels to panel
```

全屏 RGB565 是 `466 * 466 * 2 = 434312` bytes. 如果在 TE 之后才做 `lv_draw_sw_rgb565_swap()`, 会浪费同步窗口, 写屏开始得太晚; 实测撕裂线固定在屏幕中间, 这是相位问题.

## 实测

- 无 TE: 表格横向滑动撕裂明显.
- TE + 50-line partial flush: FPS 被限制在 60Hz 附近, 仍撕裂.
- TE + full refresh: 撕裂减轻, 中间仍明显.
- `rgb565 swap -> wait TE -> write`: full refresh 下撕裂基本消失.

## 上游参考 (本仓库未依赖)

Waveshare 的 `esp_lvgl_adapter` 有 `TE_SYNC` 路径, 用 GPIO ISR + semaphore, ISR 只记录 TE 到达并释放 semaphore, flush task 判断 TE 新鲜度并决定是否推迟到下一个 TE. LVGL v9 的顺序是"begin frame -> prepare color map -> wait TE -> draw bitmap -> wait TX done". 它要求 FULL render mode 和单个全屏 draw buffer, 对 AuraS3 来说需要 PSRAM 和整屏传输时间, 不是无成本的局部刷新开关.

## 当前 BSP 取舍

- `LV_DISPLAY_RENDER_MODE_PARTIAL`, 公共 LVGL double buffer helper.
- lines = `ceil(screen_height / 8)` = 59; 单 buffer `466 * 59 * 2 = 54988` bytes, 双 buffer 共 `109976` bytes, 优先 SRAM DMA.
- 只刷新 dirty area, dirty area 做 2 像素 rounder; flush 不等 TE.
- 屏内 SRAM buffer 对局部刷新足够, 但大 dirty area 仍可能被拆成多次 flush; 写 GRAM 总时间超过 panel 扫描窗口时, TE 只能固定撕裂相位, 不能保证消除撕裂.

## Display / UI 边界

- `bsp_display` public API 是 board-native async transfer API, 不提供 `fill` / `colorbars` / host-order writer.
- AuraS3 native contract 是 high-byte-first RGB565; LVGL flush 必须 `lv_draw_sw_rgb565_swap()` 后再写 CO5300.
- `bsp_ui_process()` 直接返回 LVGL timer delay, 不做 FPS clamp; BSP 不创建 UI task, task 优先级和栈由 app 决定.
- UI 只使用 LVGL; `bsp_ui` 持有 display/touch/backlight, 与直接打开 display 互斥.

## 传输注意事项

单次发送 434 KB 曾触发 `panel_io_spi_tx_color` / `co5300_spi` 的 send color data failed. 当前 `max_transfer_sz` 配为 full-frame, 但 LVGL 默认走 partial dirty flush; SPI transaction queue depth 保持 2 (历史 queue depth 3 易触发 `ESP_ERR_NO_MEM`). BSP 不手写逐行/逐块提交, `bsp_display_write()` 语义是一次 native area write.

## 后续原则

- 默认交互路径使用 PARTIAL dirty flush.
- TE 代码可以后续实验重新加入, 不污染默认 flush 语义.
- 继续研究 TE 时先让写屏时间接近或低于 16.7 ms, 否则 TE 只能移动或固定撕裂线.
- 若考虑 `esp_lvgl_adapter` TE_SYNC, 先接受 FULL render mode, 全屏 buffer 和 PSRAM/传输时间成本.
