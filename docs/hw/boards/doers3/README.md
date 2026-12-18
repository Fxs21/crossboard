# DoerS3 板级资料

立创实战派 ESP32-S3 (LCKFB SZPI-ESP32S3). 硬件真值 (pin,bus,地址,验证记录) 见 `truth_table.md`; 器件手册见 `docs/hw/specs/`.

## 本目录

| 路径 | 内容 |
|---|---|
| `truth_table.md` | 硬件真值表: pin,bus,地址,待确认项和验证记录 |
| `schematic/schematic.pdf` | 原理图,3 页 (原文件 `SCH_ESP32-S3-V1_0_1_2026-04-20.pdf`);分页图 `page-01..03.png` |
| `docs/code/doers3/` | 板厂例程参考, 当前保留 `04-audio_es7210` 和 `05-audio_es8311`; 其余已核对删除 |

## 官方来源

| 资料 | 链接 |
|---|---|
| 官方 wiki | https://wiki.lckfb.com/zh-hans/szpi-esp32s3/ |

## 官方例程包

上游例程包 (103MB) 含 14 个例程. `01`~`08` 与 BSP 对照, 已按"保留源码和资源, 剔除构建产物"的规则提取到 `docs/code/doers3/` 并逐模块核对, 当前只剩 `04`/`05-audio`; `09`~`14` 是 WiFi, BLE, 语音识别, 人脸检测和应用综合示例, 未提取. 原始 zip 已删除, 需要时从官方来源重新下载.
