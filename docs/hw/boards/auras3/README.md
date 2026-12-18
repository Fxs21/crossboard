# AuraS3 板级资料

Waveshare ESP32-S3-Touch-AMOLED-1.75. 硬件真值 (pin,bus,地址,验证记录) 见 `truth_table.md`; 器件手册见 `docs/hw/specs/`.

## 本目录

| 路径 | 内容 |
|---|---|
| `truth_table.md` | 硬件真值表: pin,bus,地址,待确认项和验证记录 |
| `schematic/schematic.pdf` | 官方原理图,3 页 (原文件 `ESP32-S3-Touch-AMOLED-1.75.pdf`) |
| `mechanical/auras3_3d_model.zip` | 结构件资料: DWG + 2D 图纸 + STP 3D 模型 (原 `ESP32-S3-Touch-AMOLED-1.75-3D.zip`) |
| `mechanical/auras3_3d_drawing_b.zip` | B 变体 2D 图纸 (DWG + PDF,无 3D 模型) |

## 官方来源

| 资料 | 链接 |
|---|---|
| 资料页 (wiki) | https://www.waveshare.net/wiki/ESP32-S3-Touch-AMOLED-1.75 |
| 商品页 | https://www.waveshare.net/shop/ESP32-S3-Touch-AMOLED-1.75.htm |
| 示例代码仓库 | https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.75 |

## 官方例程包

Waveshare 官方示例包中的 ESP-IDF 例程 `01`~`07` 曾提取供 BSP 逐模块核对, 核对完毕后已全部删除; 差异结论见 `truth_table.md` §14. Arduino 示例, `08_ESP32-S3-Touch-AMOLED-1_75-esp-brookesia` 和 `Firmware/` 未提取; 原始 zip 已删除.
