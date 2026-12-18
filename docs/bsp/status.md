# BSP 当前状态

本文只记录 `components/bsp` 的进度和待办: 已完成验证的细节在各板 truth table, 能力承诺见 `docs/bsp/capabilities.md`, API 语义见 `docs/bsp/design.md`, 示例入口见 `examples/README.md`. 文档索引见 `docs/README.md`.

## 验证规则

- 验证入口是 `examples/<module>/` 示例: 跑起来打印关键数值, 人工判断后把结论记入对应 truth table; shell 只用于调试.
- 验证基线 sha = 实际运行时的 HEAD. 文档提交不影响结论; 驱动或 public API 的代码提交使该模块回到待复测.
- 例程参考逐模块核对, 结论写入 truth table 后删除.

## 当前状态

| 板 | 已验证 | 未验证 / 限制 |
|---|---|---|
| DoerS3 | `i2c` `imu` `sdcard` `display` `backlight` `touch` `ui` `camera` `gnss` `key` `shell`; 模块验证和例程核对完成 | `audio`: 会话模型已对齐, 未按新式流程复测 |
| AuraS3 | `i2c` `imu` `sdcard` `display` `backlight` `touch` `ui` `audio` `rtc` `pmu` `shell`; `key` 实现存在但硬件待确认 | `audio`: 喇叭响度未接喇叭; `key`: GPIO0 实测无响应; `gnss`/`camera` 硬件不支持 |

PMU 补充验证 (AuraS3):

- `bsp_pmu_power_off()` USB / USB+电池 / 仅电池三场景均断电成功, 无自动回电, 短按 KEY2 可开机.
- 仅电池长按 PWR: 锁存 `POWER_KEY_LONG` 后 4.086 s 断电, 短按开机, RTC 跨关机连续.
- 电量计重新学习/保持, VBUS 插拔事件, 温度 valid 首启语义, 充电 97%->100% 的 `CHARGE_DONE` 均已记录.
- 详见 `docs/hw/boards/auras3/truth_table.md` §9.

## 未验证 / 下一步

- DoerS3 `audio`: 回采和 full-duplex 未复测; `docs/code/doers3/` 的 `04`/`05-audio` 待核对后删除.
- AuraS3 `audio`: 喇叭响度待接喇叭后补测.
- AuraS3 `key`: 用万用表确认 Key1 是否虚焊/损坏 (软件原因已排除), 见 AuraS3 truth table §2.2.
- DoerS3 `camera`: 取景方向未目视裁决, 镜头对文字确认 hmirror 是否需要.
- AuraS3 触摸多点未确认; QMI8658 gyro `gFS` 换算挂起; TE wait 研究见 `docs/hw/auras3-display-te.md`.
- AuraS3 `pmu`: AXP_IRQ 只验证了事件位, 未同步确认 raw `AXP_IRQ` 收敛到已映射事件.
- AuraS3 RTC 无电池时掉电保持未验证 (预期丢时).
