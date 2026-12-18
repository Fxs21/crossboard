# BSP 当前状态

本文档只记录 `components/bsp` 的进度面: 已完成,未验证和下一步. 板级细节和证据在各板 truth table 中,能力承诺在 `docs/bsp/capabilities.md`,示例工程的使用方式在 `examples/README.md`.

- 全仓库文档,代码入口和验证入口索引: `docs/README.md`

## 验证规则 (2026-09-23 定稿)

- 硬件验收不再由 shell 承担;shell 只保留调试能力 (寄存器读写,信息查询),不作为任何模块的通过判据.
- 验证方式改为 `examples/<module>/` 示例: 跑起来打印关键数值, 结论由人判断后记入对应 truth table; 仓库不再维护自动判据工程.
- 验证基线 sha = 跑自检时的 HEAD. 之后的文档提交不使结论失效;驱动或公共 API 的代码提交会使该模块回到待复测.
- 例程删除判据: 例程里有价值的信息 (寄存器序列,时序,地址,取舍理由,以及例程或驱动 README 里的硬件要求和注意事项) 已固化进 driver 或 truth table,且该模块无"未验证"标记.
- 删除按逐模块闭环执行: 自检通过 -> 逐项核对例程 -> 差异写入 truth table §14 -> 删例程 -> 提交.

## 已完成

- `examples/` 示例工程落地: 每个模块一个独立工程, 统一入口 `examples/build.sh`, 约定见 `examples/README.md`. 当前 11 个示例 (`audio` `camera` `gnss` `i2c` `imu` `key` `pmu` `rtc` `sdcard` `shell` `ui`), 双板全部构建通过.
- `display` / `backlight` / `touch` 三个示例已删除, 显示能力统一由 `ui` 演示: `bsp_ui_open()` 本身就组合了这三者, 单独再拆示例只重复同一套初始化.
- AuraS3 前三个模块走完新式自检闭环,真机 `PASS` (2026-09-23, sha `99a464c`): `imu` 6/6,`sdcard` 8/8,`touch` 5/5;对应例程 `03_QMI8658`,`04_SD_MMC`,`07_Touch` 已核对删除,结论见 `docs/hw/boards/auras3/truth_table.md` §14.
- AuraS3 `display` 走完新式自检,真机 `PASS` (2026-09-24, sha `57e98bd`): 7/7,含 3 个人工项;期间修复 AuraS3 panel 引用计数 (close 未归零) 让重开拿到空 panel 的缺陷;例程 `05_LVGL_WITH_RAM` 同时覆盖 `ui`.
- AuraS3 `backlight` 走完新式自检,真机 `PASS` (2026-09-24, sha `129b1ca`): 6/6,含 2 个人工项 (亮度分档, 0% -> 100% 恢复);期间修正 selftest 脏检查漏掉未跟踪文件的缺陷.
- AuraS3 `ui` 走完新式自检,真机 `PASS` (2026-09-30, sha `0430fbb`): 6/6,含 1 个人工项 (内置 widgets demo 渲染完整, 触摸跟手);期间把 ui 改成全程只 open 一次,规避面板复位亮闪;例程 `05_LVGL_WITH_RAM` 已对照删除,结论见 `docs/hw/boards/auras3/truth_table.md` §14.
- AuraS3 `shell` 走完新式自检,真机 `PASS` (2026-09-30, sha `5f4674c`): 4/4;自检结束后 repl 保留供人工调试;期间 `bsp info` 补回 `audio` / `pmu` / `camera` 三行 desc.
- AuraS3 `camera`,`gnss` 自检 app 落地,真机复跑按预期输出 `SKIP` (2026-09-30, sha `5f4674c`): camera 板上无, GNSS 模组未贴装.
- AuraS3 `rtc` 走完新式自检闭环,真机 `PASS` (2026-09-30, sha `f54f62a`): 5/5;期间新增 `bsp_rtc` public API 和 rtc 自检工程,例程 `02_PCF85063` 已对照删除,结论见 `docs/hw/boards/auras3/truth_table.md` §14.
- AuraS3 `audio` 走完新式自检闭环,真机 `PASS` (2026-10-08, sha `5b2bc27`): 10/10,1 项人工项 pending (台位未接喇叭, 响度待补测);期间把 audio 重做成会话模型 public API (三种 record mask, TDM 回采, full-duplex),例程 `06_I2SCodec` 已对照删除,结论见 `docs/hw/boards/auras3/truth_table.md` §14.
- AuraS3 `pmu` 走完新式自检闭环,真机 `PASS` (2026-10-08, sha `90dc3f7-dirty`): 7 项 0 失败 1 ignored (未接电池, 插拔电池项 pending);期间修复 `open` 失败未清空 `handle_out`,以及"新 `open` 后 ADC 首轮转换未完成即断言"两处缺陷;软件关机 USB 场景真机验证: 断电成功, 无自动回电, 关机后短按 `KEY2` 可开机;例程 `01_AXP2101` 已对照删除,结论见 `docs/hw/boards/auras3/truth_table.md` §14.
- AuraS3 `i2c` 走完新式自检, 真机 `PASS` (2026-10-08, sha `acfcff3-dirty`): 4/4; 扫描到 7 个设备与 truth table I2C 清单一致; 该 app 兼作总线诊断入口, 完整扫描表随日志输出.
- DoerS3 `i2c` 走完新式自检, 真机 `PASS` (2026-10-08, sha `32e06a9`): 4/4, 干净 sha; 扫描到 5 个设备与 truth table 一致; 阶段 6 (DoerS3 复测) 首个模块.
- DoerS3 `imu` 走完新式自检闭环, AuraS3 `imu` 同 sha 复测 (2026-10-09, sha `e6ed4b6`): 双板各 6/6 PASS; 期间把 `CTRL1` 改为显式小端 (`0x60` -> `0x40`), 等待不进 driver, `open()` 契约明确为 "配置 + 独占 + 单位", 首样本由调用方用 `bsp_imu_is_data_ready()` 把关; 真机实证 `BE` 位不生效, 手册 Table 22 矛盾处按实测; 例程 `02-attitude` 已核对删除, 结论见 `docs/hw/boards/doers3/truth_table.md` §5.
- DoerS3 `sdcard` 复测 (2026-10-09, sha `5fecc25`): 8/8 PASS, 干净 sha; 卡 `SDABC` SDHC 30003.5 MB, 1-bit @ 20 MHz; 例程 `03-micro_sd` 已核对删除, 结论见 `docs/hw/boards/doers3/truth_table.md` §5.
- DoerS3 `display` 复测 (2026-10-09, sha `f416fd8`): 7/7 PASS, 3 个人工项 `yes`, 干净 sha;复测期间修复 `fill_rect` 异步缓冲复用竞争 (frame 图案底部残留白条);例程 `06-lcd` 已核对删除, 结论见 `docs/hw/boards/doers3/truth_table.md` §5.
- DoerS3 `backlight` 复测 (2026-10-09, sha `0f54ecd`): 6/6 PASS, 2 个人工项 `yes`, 干净 sha;顺带修复重复 open 时误报的 `W ledc: GPIO 42 is not usable` 警告;配置对照并入 §5 `06-lcd` 条目.
- DoerS3 `touch` 复测 (2026-10-10, sha `caeaa8a`): 5/5 PASS, 干净 sha;例程 `08-lcd_lvgl` 覆盖 touch 和 ui, 分两块记录, 结论见 `docs/hw/boards/doers3/truth_table.md` §5.
- DoerS3 `ui` 复测 (2026-10-10, sha `98bd54d`): 6/6 PASS, 1 个人工项 `yes` (widgets demo 渲染完整, 触摸跟手), 干净 sha;两块核对完毕后例程 `08-lcd_lvgl` 已删除.
- DoerS3 `camera` 复测 (2026-10-10, sha `d914bab`): 1/1 PASS, 干净 sha;200 帧取景通路零超时;取景方向 (例程设 `hmirror(1)`, 本仓库保持默认) 未目视裁决;例程 `07-lcd_camera` 已核对删除.
- DoerS3 `gnss` 复测 (2026-10-10, sha `646235d`): 2/2 PASS, 干净 sha;P1 座模组, 室内无定位状态下持续输出 `GNRMC`/`GNVTG`/`GNGGA`/`GNGSA`;例程包无 GNSS 条目, 无删除项.
- DoerS3 `shell` 复测 (2026-10-10, sha `d849d5e`): 4/4 PASS, 干净 sha;自检后 repl 保留供人工调试, `bsp info` 手工核对正常;至此阶段6除 `audio` 暂跳过外全部完成.
- PMU 接口重构并真机验证 (2026-12-15, AuraS3): `bsp_pmu_status_t` 按 supply / battery / charger / temperature 四组划分, AXP2101 驱动同步分组; `bsp_pmu_event_t` 的常量由宏改为匿名枚举 (位掩码, 具名枚举会强制转换); 所有句柄参数统一命名 `handle`. 温度增加 `valid` 标志: ADC 通道在 open 后 短期内读到 0, 换算公式会把 0 映射成 385.7 C, 远超手册 5.1 的 -40~125 C 范围, 现在判为无效并给出 -1.0f, 调用方不必猜数值含义.
- PMU `power_off()` 修正 (2026-12-15): `REG10H` 的 bit1 (Restart) 与 bit0 (Soft PWROFF) 都是 RWAC, 原实现读-改-写可能把残留的 Restart 位一起写回, 变成同时重启和关机; 现在写回前显式清除两个 RWAC 位.
- PMU 电量计学习过程实测确认 (2026-12-15, AuraS3): 接上电池后 `battery_percent` 从 0 变为 97 再到 100, 说明 `REGA4H` 的 0 是"电量计尚未算出结果"而非"电池没电"; 该语义已写入 `bsp_pmu_battery_t` 注释.
- `bsp_display_info_t` 改名为 `bsp_display_desc_t`, `bsp_display_get_info(handle)` 改为无参 `bsp_display_get_desc()`, 与其余十个外设的 `bsp_xxx_get_desc()` 统一.
- PMU USB 插拔事件与电池场景真机验证 (2026-12-16, SD 卡日志): 拔 USB 锁存 `VBUS_REMOVE`, 插回锁存 `VBUS_INSERT` + `CHARGE_START`, 供电状态按预期从 USB 切到电池再切回; USB+电池下长按 PWR 关机/短按开机, 两次开机间隙 RTC 各走 8 s (装电池后 RTC 跨系统关机保持走时); 电池保持连接时 `battery_percent` 前后都是 100%, 用户确认早前 100% -> 71% -> 100% 是拔插电池让电量计重新学习, 关机本身不会让估算归零. 方法为临时固件 + SD 卡日志, 未入库.
- PMU 仅电池下 PWR 长按关机验证 (2026-12-18, `/sdcard/pmu_btn.csv`): 拔 USB 后 `vbus_good`=0 / discharging / sys ~4140 mV; 长按 PWR 锁存 `POWER_KEY_LONG` (0x80) 后日志继续 4.086 s 停止, 无自动回电; 短按 PWR 开机, boot 间隙 RTC +12 s; 期间插 USB 锁存 `CHARGE_START|VBUS_INSERT` (0x11) 并进 CC/CV/done.
- PMU 软件关机三场景真机验证 (2026-12-17, SD 卡日志 `/sdcard/pmu_off.csv`): 临时固件在 `POWER_KEY_SHORT` 事件时调用 `bsp_pmu_power_off()`, 调用前 fsync+fclose 日志并写 `# POWEROFF_REQ`; USB+电池 (rtc 00:01:22) 与仅电池 (rtc 00:01:53) 两次调用后无 `# POWEROFF_RETURNED`、无自动回电, 用户停约 10 s 后短按 PWR 开机; 每次开机 `# CLEAR ev=0`. 同日志确认: 冷启动首 2 行 `temperature.valid=0` / `celsius=-1.0` / `sys=0` (约 1 s 后 valid=1); 充电 97%->100% 完成时锁存 `CHARGE_DONE` (0x20); 插 USB 瞬间有 `0x12` + vbus 16369 瞬态后转 `0x11`. 方法为临时固件 + SD 卡日志, 未入库.
- AXP2101 电源树核对 (2026-12-17, 原理图 page 1): 仅 DCDC1→`VCC3V3` 和 ALDO1→`A3V3` 接负载; 充电 buck (SW/LP2/RP2)→`VSYS`/`PS`; DCDC2~4/ALDO2~4/BLDO/CPUSLDO/DLDO 未接负载; TS 经 RP4 10K 热敏电阻到 GND (板上确有 NTC); PWROK→ESP32-S3 `CHIP_PU`. 详见 truth table §9.
- PMU 事件分发定案 (2026-12-18): 保持轮询、app 侧回调. `AXP_IRQ` 只接 TCA9554 P5, 无 SoC GPIO 中断线; BSP 不新增回调或后台任务, app 自行按 100~500 ms 轮询 `get_events(handle, &ev, true)` 并分发. 当前仓库内只有 `examples/pmu` 使用 get_status/get_events; xtrack 的 `hal_power_get_info()` 尚未在板侧实现. 详见 docs/bsp/design.md.
- 旧口径真机能力 (未按新式自检复测): DoerS3 audio.
- camera viewfinder (capture -> byte-swap -> display) 连续通路真机通过.
- 测量数据,日志和逐项细节见各板 truth table.

## 未验证 / 暂停

- AuraS3 GNSS: 板上未贴模组,已按 `BSP_BOARD_UNSUPPORTED` 走共享 stub,不再作为待验证项;贴装模组后需恢复 `auras3/gnss.c` 并复测 baud / TX,RX 方向 / reset 极性.
- AuraS3 audio 喇叭响度未验证: 台位未接喇叭, 自检人工项 pending;回采判据与喇叭无关, 接上喇叭后补测该人工项.
- DoerS3 audio (含回采和 full-duplex) 未复测: board port 已对齐新设计, `supports_full_duplex` 暂为 `false`.
- DoerS3 camera 取景方向未目视确认: 例程对 GC0308 设 `set_hmirror(1)`, 本仓库保持 sensor 默认;裁决: 跑 `examples/camera` 时镜头对文字, 可读 = 默认正确, 左右反字 = 需补 hmirror.
- AuraS3 触摸多点能力未真机确认,当前只承诺单点 (`max_points = 1`).
- QMI8658 gyro 量程换算挂起 (2026-10-09): 驱动 enum 把 `CTRL3` 的 `gFS=100` 记为 `512dps`, 手册 Table 22 为 ±256dps; 若按手册, gyro 读数偏大约 2 倍; 先不改代码, 修复后需双板复测 `imu`.
- TE wait 默认不启用,后续研究参考 `docs/hw/auras3-display-te.md`.
- AuraS3 `pmu` AXP_IRQ 收敛未单独验证: driver `open` 时把 IRQ 使能收敛到映射位 (`REG40H`=0, `REG41H`=0xFC, `REG42H`=0x18), 预期 `AXP_IRQ` 只随已映射事件拉低; 12-16/12-17/12-18 的 SD 日志验证了 `get_events()` 事件位, 但没有同步读 TCA9554 P5 的 raw `AXP_IRQ` 电平. 需要临时固件同时记录 `SYS_OUT`/`AXP_IRQ` 才能确认.
- AuraS3 RTC 无电池时的掉电保持未验证: 装电池时跨系统关机走时已验证 (2026-12-16 两次 PWR 关机间隙各 +8 s; 2026-12-17 两次软件关机间隙 +11 s / +10 s); 板上无独立备份电池, VBACKUP 只接网络 VBAT2 (对照表名 CHG RTC), 无电池时拔 USB 预期丢时.
- `key`: DoerS3 通过 (`examples/key` 人工确认电平正常), 例程 `01-boot_key` 已按删除闭环删除;AuraS3 实测异常 —— `GPIO0` 恒为高, 按键无响应, 软件原因已排除, 待万用表确认 Key1 是否虚焊/损坏, 详见 `docs/hw/boards/auras3/truth_table.md` §2.2.

## 下一步

1. 阶段4 (AuraS3 铺开): `pmu` 自检与软件关机三场景,`i2c` 总线自检已完成;`gnss` 因模组未贴装退出支持面 (走共享 stub).
2. 阶段5 (AuraS3 收尾): 每完成一个模块就走一次删除闭环;AuraS3 例程 `01`~`07` 已全部核对删除.
3. 阶段6 (DoerS3): 复测完成 (`i2c`,`imu`,`sdcard`,`display`,`backlight`,`touch`,`ui`,`camera`,`gnss`,`shell` 全部走完闭环), 仅 `audio` 暂跳过 (回采和 full-duplex 未复测).
4. AuraS3 GNSS 待硬件: 贴装模组后才能验证 `38400` baud,TX/RX 方向和 `GPS_RST` reset 极性.
5. 例程目录 `docs/code/doers3/` 剩余 `04`/`05-audio`, 等 DoerS3 audio 复测后核对删除.
6. AuraS3 `key` 硬件待确认: 用万用表测按住 BOOT 时 `GPIO0` 对地电压和按键通断;若按键正常则回到软件侧继续查, 若确认为硬件问题则在 truth table §2.2 记录后关闭该项.
