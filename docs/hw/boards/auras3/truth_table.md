# AuraS3 硬件真值表

依据同目录 `schematic/schematic.pdf`, Waveshare 官方 ESP-IDF BSP, Arduino v3.3.5 `pin_config.h` 和真机验证整理. 本文件是板级硬件事实和验证记录的唯一出处; 能力承诺见 `docs/bsp/capabilities.md`, 进度见 `docs/bsp/status.md`. 官方例程已核对删除, 取舍见 §14.

## 1. 板卡与外设

| 项目 | 真值 | 备注 |
|---|---|---|
| 板卡 | Waveshare ESP32-S3-Touch-AMOLED-1.75 | 官方资料 |
| MCU | ESP32-S3 | 官方资料 |
| Display | CO5300 AMOLED, QSPI, `466 x 466` 圆形 | 官方 BSP |
| Display 可用区 | 内接正方形约 `330 x 330` | 由圆形几何推出; BSP 不做圆裁切 |
| Touch | CST9217 | 官方 BSP |
| IMU | QMI8658 | 真机 `i2c_scan` |
| Audio codec | ES8311 + ES7210 | 真机 `i2c_scan` |
| PMU | AXP2101 | 真机 `i2c_scan`; 详见 §9 |
| RTC | PCF85063ATL | 真机 `i2c_scan`; 详见 §10 |
| IO expander | TCA9554PWR | 真机 `i2c_scan` 地址 `0x20` |
| SD card | 1-bit SDMMC | `CLK=GPIO2`, `CMD=GPIO1`, `D0=GPIO3` |
| GNSS | 硬件不支持 | `bsp_gnss` 走 shared stub, `present=false` |
| Camera | 硬件不支持 | `bsp_camera` 走 shared stub, `present=false` |

## 2. 总线与地址

| 项目 | 真值 | 来源/备注 |
|---|---|---|
| 主 I2C | `I2C_NUM_1`, SDA `GPIO15`, SCL `GPIO14`, 400 kHz | 当前 BSP 配置 |
| ES8311 | `0x18` | 真机 `i2c_scan` |
| TCA9554PWR | `0x20` | 真机 `i2c_scan` |
| AXP2101 | `0x34` | 真机 `i2c_scan` |
| ES7210 | `0x40` | 真机 `i2c_scan` |
| PCF85063 | `0x51` | 真机 `i2c_scan`; 不要与 CO5300 command `0x51` 混淆 |
| CST9217 | `0x5A` | 真机 `i2c_scan` |
| QMI8658 | `0x6B` | 真机 `i2c_scan`; fallback `0x6A` |

真机 `i2c_scan` 共 7 个设备, 与上表一致. 此前记录的 Arduino `I2S_MCK_IO=16` 与 `MCLKPIN=42` 冲突已按 `GPIO42` 收敛; SD 已确认使用 SDMMC 1-bit, 不再使用 SDSPI.

## 2.1 IO expander, TCA9554PWR

| TCA9554 IO | 连接网络 | 用途 |
|---|---|---|
| P0..P2 | NC | 未连接 |
| P3 | RTC_INT | PCF85063 中断输入 |
| P4 | SYS_OUT / EXIO4 | KEY2/PWRON 状态输入 |
| P5 | AXP_IRQ | AXP2101 中断输入, 低有效 |
| P6 | QMI_INT | QMI8658 中断输入 |
| P7 | GPS_RST | GNSS 硬件不支持, 当前未使用 |

- 原理图: `KEY2` 拉低 `PWRON` 节点, 经 `R12 1K` 驱动 NMOS `T1`; `SYS_OUT` 由 `R9 10K` 上拉到 `VCC3V3`, 可被 `T1` 拉低. `PWRON` 经 `RP6 510R` 到该节点.
- 实测极性: `KEY2` 松开时 `SYS_OUT=0`, 按下时 `SYS_OUT=1`; `AXP_IRQ` 空闲为 `1`, 有 pending IRQ 时为 `0`.
- 信号只能由 TCA9554 通过 I2C 读取, 没有到 ESP32 GPIO 的中断线; 不进入 public PMU API.

## 2.2 KEYS

| 按键 | 丝印 | 连接 | 备注 |
|---|---|---|---|
| Key1 | BOOT | ESP32-S3 `GPIO0` | `R7 10 kΩ` 上拉, `C14 100 nF`; 按下为低 |
| Key2 | PWR | AXP2101 `PWRON` | 经 NMOS 生成 `SYS_OUT / EXIO4`; 事件走 `bsp_pmu` |
| 复位键 | RST | `CHIP_PU` | `R8 10 kΩ` + `C15 100 nF`; 硬件复位, 软件不可读 |

- `CHIP_PU` 是 ESP32-S3 的 enable/reset, AXP2101 `PWROK` 也接到该网络; 它不是电源键, 不能直接切断整板电源.
- `GPIO0` 同时是 ROM 下载模式 strap 脚; BSP 只在运行期按输入读取.
- Key2 的硬件行为见 §9; 电源键不属于 `bsp_key`.

### Key1 实测异常 (2026-12-09, 待万用表确认)

`examples/key` 在 AuraS3 上无响应; 直接读 `GPIO0` 的三阶段结果: 内部上拉开 + 按 BOOT 10 s 恒为 `1`; 内部上拉关为 `1`; 内部下拉开仍为 `1`. 外部上拉 `R7` 正常, 但 Key1 没有形成到 GND 的通路. 已排除引脚/极性/冲突/双板代码差异. 待测按住 BOOT 时 `GPIO0` 对地电压和按键通断; 结论前 AuraS3 `bsp_key` 按硬件待确认看待.

## 3. Display, CO5300 AMOLED QSPI

| 信号 | GPIO | 备注 |
|---|---:|---|
| LCD_CS | `GPIO12` | 官方 BSP `BSP_LCD_CS` |
| LCD_PCLK | `GPIO38` | QSPI clock |
| LCD_DATA0..3 | `GPIO4..7` | QSPI data |
| LCD_RST | `GPIO39` | 官方 BSP |
| LCD_TE | `GPIO13` | 硬件事实, 默认不启用 TE wait |
| LCD_BACKLIGHT | NC | AMOLED 无独立 PWM 背光 |
| SPI host | `SPI2_HOST` | 当前 BSP |

- Panel driver: 官方 `espressif/esp_lcd_co5300`; native stream 为 high-byte-first RGB565, LVGL flush 先 `lv_draw_sw_rgb565_swap()`.
- LVGL 使用 PARTIAL, double buffer, 59 行; CO5300 QSPI 局部刷新要求 2 像素对齐, board port 做 rounder.
- 每次 `open` 做硬件 reset: RST 拉低 10 ms, 拉高后等 150 ms; 亮度命令先发 `51 00`, 由 UI/backlight 再设.
- 已确认 display 7/7 (2026-09-24, sha `57e98bd`) 和 UI 6/6 (2026-09-30, sha `0430fbb`); UI 人工确认 widgets demo 渲染完整且触摸跟手.
- TE wait 默认关闭; 实验记录见 `docs/hw/auras3-display-te.md`.

## 4. Brightness / Backlight

| 项目 | 真值 |
|---|---|
| 控制方式 | CO5300 command `0x51` |
| 范围 | public `0..100%`, 映射到 panel `0..255` |
| 默认 | `0` (首帧后由 UI 显式打开) |

- `bsp_backlight_open()` 是 AMOLED brightness proxy, 不暴露 CO5300 细节; `bsp_ui_set_backlight()` 推荐给 UI 使用.
- 亮度映射真机确认 (2026-09-24, sha `129b1ca`): 10% -> 25, 50% -> 127, 100% -> 255; `>100` 收敛到 100; 0%/100% 可恢复.

## 5. Touch, CST9217

| 项目 | 真值 | 来源/备注 |
|---|---|---|
| I2C | SDA `GPIO15`, SCL `GPIO14` | 官方 BSP |
| RESET / INT | `GPIO40` / `GPIO11` | 官方 BSP |
| 地址 | `0x5A` | 真机 `i2c_scan` |
| 坐标范围 | `466 x 466`; mirror x/y, 不 swap | 当前 BSP 对齐官方 |
| 多点 | 未真机确认, 当前承诺单点 | `max_points = 1` |

## 6. SD card

| 信号 | GPIO | 用途 |
|---|---:|---|
| SD_CLK | `GPIO2` | SDMMC CLK |
| SD_CMD | `GPIO1` | SDMMC CMD |
| SD_D0 | `GPIO3` | SDMMC DAT0 |

- 挂载点 `/sdcard`, FAT, 1-bit SDMMC @ 20 MHz. 真机 mount/读写确认.
- 历史 SDSPI 使用过 `GPIO41`; 切换到 SDMMC 后 `GPIO41` 不再用于 SD.
- SDIO 探测阶段 `cmd=52/5 command not supported` 日志, `mounted: 1` 即为成功.

## 7. IMU, QMI8658

| 项目 | 真值 | 来源/备注 |
|---|---|---|
| I2C | `GPIO15` / `GPIO14` | 主 I2C |
| 地址 | `0x6B` (fallback `0x6A`) | 真机 `i2c_scan` |
| 中断 | TCA9554 P6 `QMI_INT` | BSP 当前轮询 |
| 验证 | 2026-10-09, sha `e6ed4b6`: 6/6 PASS | accel 模长 9.95~10.06 m/s^2, 温度约 29.2 C |

- `open()` 完成配置和独占, 首样本由调用方用 `bsp_imu_is_data_ready()` 把关.
- `CTRL1` 显式写 `0x40` (`ADDR_AI=1`, `BE=0`); 真机实证 `BE=1` 时芯片仍按小端输出, 手册 Table 22 与实测矛盾处按实测.

## 8. Audio, ES8311 + ES7210 + I2S

| 信号 | GPIO | 连接 |
|---|---:|---|
| I2C | `GPIO15` / `GPIO14` | codec control |
| I2S_BCLK | `GPIO9` | ES8311/ES7210 SCLK |
| I2S_WS | `GPIO45` | LRCK |
| I2S_DOUT | `GPIO8` | ESP32 -> ES8311 DSDIN |
| I2S_DIN | `GPIO10` | ES7210 SDOUT -> ESP32 |
| I2S_MCLK | `GPIO42` | codec MCLK |
| PA enable | `GPIO46` | NS4150B CTRL, 直连 GPIO |

| 芯片 | 地址 | 角色 |
|---|---:|---|
| ES8311 | `0x18` | playback DAC; `ASDOUT` 未接, 不允许作为录音 ADC |
| ES7210 | `0x40` | record ADC; MIC1/MIC2 + 回采 MIC3 |

- 播放: ESP32 DOUT -> ES8311 -> NS4150B -> speaker. 录音: 双麦 -> ES7210 -> ESP32 DIN. 回采: ES8311 OUTP/OUTN -> ES7210 MIC3, 在 TDM slot 1.
- 三种录音 mask: `0`, `MIC1|MIC2`, `MIC1|MIC2|LOOPBACK`; 通道顺序 `[MIC1, 回采, MIC2]`; 语义见 `docs/bsp/audio.md`.
- full-duplex 真机确认 (2026-10-08, sha `5b2bc27`): 播放 1 kHz 时回采通道 rms 3424, tone_ratio 0.495, 峰值 1000 Hz.
- 喇叭响度未验证 (台位未接喇叭), 接喇叭后补测. ES8311 driver 对内部 `GPIO_REG44` 首次写失败做 retry.

## 9. PMU, AXP2101

| 项目 | 真值 |
|---|---|
| I2C | 主 I2C `GPIO15/14`, 地址 `0x34` |
| IRQ | `AXP_IRQ` -> TCA9554 P5 (`EXIO5`), 低有效, `RP5 10K` 上拉到 `VCC-RTC` |
| PWRON / SYS_OUT | `KEY2` -> `PWRON`; 经 NMOS 生成 `SYS_OUT` -> TCA9554 P4 (`EXIO4`) |
| PWROK | ESP32-S3 `CHIP_PU` |
| RTCLDO | `VCC-RTC` -> PCF85063 VDD; 经 `R33 0R` -> GPS V_BCKP |
| VBACKUP | 网络 `VBAT2` (对照表名 `CHG RTC`); 未见独立纽扣电池 |
| TS | `RP4 10K` NTC 到 GND; BSP 只关闭 TS ADC 测量通道, 不读取电池温度 |
| CHGLED | 仅网络标签, 未见 LED 器件 |

电源路径: `VBUS(37)` -> `VMID(36)` -> 内部 buck -> `SW(35)` + `LP2 1uH` -> `RP2 0.01R` -> `VSYS(34)/PS`; `VIN1` 和 `ALDOIN` 取电自 `PS`. `BAT(33)` 经内部 BATFET 接 VSYS, 电池座 `J1` 网络 `VBAT1`.

| 输出 | 负载 |
|---|---|
| DCDC1 | `VCC3V3`: ESP32-S3/LCD/SD/触摸/音频/IMU/TCA9554 |
| ALDO1 | `A3V3`: ES8311/ES7210 模拟电源 |
| DCDC2~4, ALDO2~4, BLDO1/2, CPUSLDO, DLDO1/2 | 未接负载 (对照表中的 0.9V/1.2V/1.8V 等只是名称) |

KEY2 时序 (AXP2101 `REG27H`):

| 动作 | 阈值 | 结果 |
|---|---|---|
| 运行中短按 | < `IRQLEVEL` (默认 1.5 s) | 锁存 `POWER_KEY_SHORT` |
| 运行中按住 | >= `IRQLEVEL` | 锁存 `POWER_KEY_LONG` |
| 继续按住到 `OFFLEVEL` | 默认 6 s, 受 `REG22H[1]` 控制 | PMU 硬件关机 |
| 关机状态下按住 | >= `ONLEVEL` | 开机 |

BSP 事件位: `VBUS_INSERT 0x01`, `VBUS_REMOVE 0x02`, `BATTERY_INSERT 0x04`, `BATTERY_REMOVE 0x08`, `CHARGE_START 0x10`, `CHARGE_DONE 0x20`, `POWER_KEY_SHORT 0x40`, `POWER_KEY_LONG 0x80`. IRQ 使能在 open 时收敛到这些位 (`REG40H=0`, `REG41H=0xFC`, `REG42H=0x18`).

BSP API: `open / close / get_status / get_events / power_off`; `open` 固定完成 ADC, fuel gauge 和 IRQ 使能; 事件为 latch, app 轮询 `get_events(clear=true)`. 不暴露 raw register 或 rail/充电参数控制.

真机验证记录:

- 状态读取: VBUS, 电池, system voltage, PMU 温度和 `battery_percent` 均确认; 冷启动首 2 行 `temperature.valid=0` / `celsius=-1.0` / `sys=0`, 约 1 s 后 valid=1; 充电阶段 CC/CV/done/not-charging 可读.
- 事件: 拔 USB 锁存 `VBUS_REMOVE` (0x02), 插回锁存 `VBUS_INSERT|CHARGE_START` (0x11); 插回瞬态 `vbus_voltage_mv` 读到 16369/16370, 下一帧恢复 ~5024. 电池插拔产生 `BATTERY_INSERT`/`BATTERY_REMOVE`; 97%->100% 锁存 `CHARGE_DONE` (0x20).
- 电量计: 刚上电/插电池可能读 0, 随后学习; 一次 `100% -> 71% -> 100%` 由拔插电池重新学习导致, 关机本身不清零. `REGA4H` 是估算值, 可信电量看 `battery.voltage_mv`; BSP 不操作 `REGA1H/REGA2H`.
- KEY2: 短按锁存 0x40, 长按锁存 0x80; 按下期间 `SYS_OUT=1`, 松开 `0`; pending IRQ 时 `AXP_IRQ=0`. USB+电池下长按后约 4.1 s 断电 (2026-12-16); 仅电池下长按后 4.086 s 停止并需短按 PWR 开机 (2026-12-18, `/sdcard/pmu_btn.csv`).
- `bsp_pmu_power_off()`: USB (2026-10-08), USB+电池 与仅电池 (2026-12-17, `/sdcard/pmu_off.csv`) 三场景均断电成功, 无自动回电; 短按 KEY2 可开机; 调用后无 `POWEROFF_RETURNED`.
- RTC 跨关机: 装电池时 PWR 长按关机/开机间隙 RTC 各 +8 s; 软件关机/开机 +11 s / +10 s; 仅电池长按后 boot 间隙 +12 s. 无电池时未验证.
- Rail: 只有 DCDC1 (VCC3V3) 和 ALDO1 (A3V3) 接负载, 都是整板必需, 因此不开放 rail control.
- 未验证: `AXP_IRQ` 使能收敛后是否只随已映射事件拉低, 尚未用临时固件同步记录 raw `AXP_IRQ` 电平.

## 10. RTC, PCF85063

| 项目 | 真值 |
|---|---|
| I2C | 主 I2C, 地址 `0x51` |
| VDD | AXP2101 `RTCLDO` / `VCC-RTC`; PMU 关机时保持输出 |
| VBACKUP | AXP2101 pin 27 -> `VBAT2` (`CHG RTC`); 未见独立备份电池 |
| interrupt | `INT` -> TCA9554 P3 (`EXIO3`); TCA9554 INT 未接 ESP32 |
| CLKOUT | 未连接 |

- `bsp_rtc` 支持读写时间和 OS 丢时标志; 固定 24H, 写秒清 OS 并重算 weekday; 越界字段拒绝.
- 装电池时 RTC 跨系统关机走时已验证 (见 §9); 装电池测试中 `valid` 始终为 false 是因为从未调用 `bsp_rtc_set_time()` 清 OS, 时间从 RTC 起振累加, 不代表真实时刻.
- 无电池时掉电保持未验证 (预期丢时). 不做 alarm/timer/CLKOUT/ppm/RAM byte.

## 11. GNSS

硬件不支持 GNSS, `bsp_gnss` 走 shared stub, `present=false`, 相关 API 返回 `ESP_ERR_NOT_SUPPORTED`.

## 12. Camera

硬件不支持 camera, `bsp_camera` 走 shared stub, `present=false`, 相关 API 返回 `ESP_ERR_NOT_SUPPORTED`.

## 13. 当前 BSP 映射

| BSP 模块 | 状态 | 依据 |
|---|---|---|
| `bsp_board` | 已实现 | shell `bsp info` 读取 desc |
| `bsp_display` | 已实现 | CO5300 native async transfer + done callback; 有 `get_desc` |
| `bsp_ui` | 已实现 | LVGL display/indev/背光组合 |
| `bsp_backlight` | 已实现 | CO5300 `0x51` 映射 |
| `bsp_key` | 已实现, 硬件待确认 | `GPIO0` BOOT 键实测无响应, 见 §2.2 |
| `bsp_touch` | 已实现 | CST9217 单点 |
| `bsp_sdcard` | 已实现 | SDMMC 1-bit |
| `bsp_imu` | 已实现 | QMI8658 |
| `bsp_audio` | 已实现 | ES8311 + ES7210, full-duplex/回采已验证 |
| `bsp_gnss` | 不支持 | 硬件不支持, shared stub |
| `bsp_pmu` | 已实现 | AXP2101; 见 §9 |
| `bsp_camera` | 不支持 | 硬件不支持, shared stub |
| `bsp_rtc` | 已实现 | PCF85063ATL |

## 14. 例程对照结论

Waveshare 官方 ESP-IDF 例程 `01`~`07` 曾用于逐模块核对, 核对完毕后已全部删除; 差异结论保留如下. 核对基线 sha, 日期见各小节.

### 03_QMI8658 -> `bsp_imu`

一致项: 地址 `0x6B` (fallback `0x6A`), `CTRL1` 地址自增, accel/gyro 12 字节 burst 小端解析, `STATUS0 & 0x03` 判就绪, 温度通道.

| 例程行为 | 本仓库取舍 | 理由 |
|---|---|---|
| accel `4G@1000Hz`, gyro `64dps@896.8Hz` | accel `8G@1000Hz`, gyro `512dps@1000Hz` | 覆盖更大动态范围 |
| 开 accel/gyro LPF | `CTRL5` 保持 0 | 交付原始读数, 滤波交给上层 |
| 默认 self-test | 不开 self-test | 产测动作不进 `open()` |
| I2C 100 kHz | 400 kHz | 全板统一 |
| `CTRL1` 保持出厂 `BE=1` 并按小端解析 | 显式写 `0x40` (`BE=0`) | 真机实证 `BE=1` 仍按小端输出; 手册矛盾按实测 |

### 04_SD_MMC -> `bsp_sdcard`

一致项: `CLK=GPIO2`, `CMD=GPIO1`, `D0=GPIO3`, 1-bit, `/sdcard`, `max_files=5`, 20 MHz, 内部上拉.

| 例程行为 | 本仓库取舍 | 理由 |
|---|---|---|
| `format_if_mount_failed = true` | `false` | 格式化破坏性, BSP 不自动执行 |
| `allocation_unit_size = 16 KB` | 32 KB | 批量写减少 FAT 簇链开销 |
| `CONFIG_FATFS_VFS_FSTAT_BLKSIZE=4096` | IDF 默认 | 当前无敏感路径 |
| 挂载前拉低 TCA9554 P0..P2/P7 200 ms | 不复制 | P0..P2 未连接, P7 是 GPS_RST; 会误动外部功能 |
| I2C 200 kHz | 400 kHz | 全板统一 |

### 07_Touch -> `bsp_touch`

一致项: 地址 `0x5A`, `RST=GPIO40`, `INT=GPIO11`, `466x466`, `mirror_x/y=true`, `swap_xy=false`.

| 例程行为 | 本仓库取舍 | 理由 |
|---|---|---|
| I2C 100 kHz | 400 kHz | 全板统一 |
| 30 ms 轮询读点 | 按需刷新并缓存, 1.5 s 无上报清缓存 | 降低 I2C 占用和延迟 |
| 请求 2 点 | 仅单点 | 未真机确认多点 |
| `setMaxCoordinates(466, 466)` | `465` | 镜像轴取 `x_max - x` |

### 05_LVGL_WITH_RAM -> `bsp_ui`

一致项: 面板 pin 和 QSPI 参数, `466x466` RGB565, init 序列, 2 像素 rounder; LVGL render mode PARTIAL.

| 例程行为 | 本仓库取舍 | 理由 |
|---|---|---|
| `esp_lcd_sh8601` | `esp_lcd_co5300` | 屏实际是 CO5300 |
| init `51 FF` 满亮 | `51 00`, 由 UI/backlight 后设 | 避免亮脏首帧 |
| `2B`/`11` 后各 600 ms | `2B` 无延迟, `11` 后 60 ms | CO5300 组件默认; 真机无异常 |
| draw buffer 2 x 116 行, DMA | 2 x 59 行, 优先 SRAM DMA | 总量 ~110 KB, 放进内部 SRAM |
| LVGL 8 + 手写 esp_timer/task | LVGL 9 + `bsp_ui` | app 不接触 LVGL port |

### 02_PCF85063 -> `bsp_rtc`

一致项: 地址 `0x51`, 秒..年 7 字节 burst, OS 标志, BCD, 24H, weekday 计算.

| 例程行为 | 本仓库取舍 | 理由 |
|---|---|---|
| alarm/timer/CLKOUT/stop | 不做 | INT 未到 SoC, CLKOUT 未连接 |
| I2C 100 kHz | 400 kHz | 全板统一 |
| 秒寄存器 >59 判探测失败 | 只读 CTRL1 探测 | 避免总线毛刺误判 |
| 读回 12H 才强制 24H | `open()` 无条件 24H | API 固定 24H |
| 不校验字段 | 校验 2000..2099/1..12/1..31/0..23/0..59 | 区分调用错误和芯片故障 |
| 暴露 weekday | 不暴露 | weekday 只是计数器 |

### 06_I2SCodec -> `bsp_audio`

一致项: MCLK `GPIO42`, BCLK `GPIO9`, WS `GPIO45`, DO `GPIO8`, DI `GPIO10`, PA `GPIO46`, I2C `GPIO15/14`, ES8311 `0x18`, 16-bit, 默认音量 80, 16 kHz.

| 例程行为 | 本仓库取舍 | 理由 |
|---|---|---|
| echo 用 ES8311 ADC | 录音走 ES7210, 回采 ES8311 -> ES7210 MIC3 | ES8311 ASDOUT 未接 |
| MCLK multiple 384 | 256 | 16-bit 只需 256 |
| app 自建播放 task | `play_write` 由调用方按 chunk 驱动 | API 不内置 task |
| 开机 PA 常开 | `play_start` 开, `play_stop`/`close` 关 | 避免静音期底噪和空载 |
| 同时 enable TX/RX | 按需 enable, TX 预载静音 | 避免 underrun 残音 |
| 固定 16 kHz | 8000..48000 Hz 运行时可配 | 回采需要 3 通道 TDM |
| I2C 100 kHz | 400 kHz | 全板统一 |

### 01_AXP2101 -> `bsp_pmu`

一致项: 地址 `0x34`; ADC 测量使能 (电池/USB/系统电压/温度), TS ADC 关闭 (板上有 RP4 10K NTC, BSP 不读电池温度); IRQ 事件位与 `REG41H=0xFC` / `REG42H=0x18` 一致; IRQ 读后清 latch; 充电阶段枚举; `enableGauge()` 写 `REG18H[3]`.

| 例程行为 | 本仓库取舍 | 理由 |
|---|---|---|
| 设置充电电流/截止/目标电压 | 不改充电参数 | 电池和产品策略, 未经整机验证不进 BSP |
| 注释形式的 DC/ALDO/BLDO/DLDO 控制 | 不开放 rail control | 仅 DCDC1/ALDO1 接负载且整板必需, 误改会掉电 |
| 走主 I2C `GPIO15/14`, `INT -1` | 同左 | 无 SoC GPIO 中断线 |
| legacy I2C 100 kHz | `i2c_master` 400 kHz | 全板统一 |
| GPIO 中断 + queue + task; 1 s 轮询 | 无回调无后台任务, 轮询 `get_events`, latch 语义 | AXP_IRQ 经 TCA9554 才可见 |
| 不演示软件关机 | `bsp_pmu_power_off()` 进 public API, 三场景已验证 | 关机能力由本仓库补充 |

### 待办

- 触摸多点能力: 真机确认后再决定是否承诺 `max_points > 1` 及相关 API.
