# BSP 当前状态

本文只记录 `components/bsp` 的未验证项. 各模块的验证结果和基线 sha 在各板 truth table; 能力承诺见 `docs/bsp/capabilities.md`, API 语义见 `docs/bsp/design.md`, 验证规则见 `AGENTS.md` §6.

## 未验证 / 下一步

- DoerS3 `audio`: 会话模型, 回采和 full-duplex 未按新流程复测; `docs/code/doers3/` 的 `04`/`05-audio` 待核对后删除.
- AuraS3 `audio`: 喇叭响度待接喇叭后补测.
- AuraS3 `key`: Key1 硬件待确认, 见 AuraS3 truth table §2.2.
- DoerS3 `camera`: 取景方向待目视裁决, 见 DoerS3 truth table `DVP 摄像头, GC0308` 段.
- AuraS3 `touch`: 多点未确认, 见 AuraS3 truth table §5; TE 实验见 `docs/hw/auras3-display-te.md`.
- QMI8658 gyro `gFS` 换算待确认.
- AuraS3 `pmu`: `AXP_IRQ` 使能收敛到已映射事件尚未验证, 见 AuraS3 truth table §9.
- AuraS3 `rtc`: 无电池时掉电保持未验证 (预期丢时).
