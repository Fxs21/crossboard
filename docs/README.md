# 文档索引

本文件是仓库文档索引和文档职责的唯一出处,维护规则见 `AGENTS.md` §5. 仓库目的和快速开始见根 `README.md`;coding agent 协作规则见 `AGENTS.md`.

## 文档

`<board>` 当前为 `doers3` 和 `auras3`.

| 文档 | 唯一职责 |
|---|---|
| `bsp/design.md` | BSP 结构,分层职责,通用 API 语义,错误和并发边界 |
| `bsp/capabilities.md` | 双板支持矩阵,public API 一览和 `desc` 约定 |
| `bsp/status.md` | BSP 未验证项和下一步 |
| `bsp/porting-guide.md` | 新增 board port 的接入指南和实现模板 |
| `bsp/audio.md` | 音频信号链,通道模型和用法 |
| `hw/boards/<board>/truth_table.md` | 板级硬件事实, pin/bus/地址,验证记录和例程取舍 |
| `hw/boards/<board>/README.md` | 板级资料入口和官方来源 |
| `code/<board>/README.md` | 板厂例程的提取范围和保留内容 |
| `hw/specs/README.md` | 器件资料索引 |
| `hw/auras3-display-te.md` | AuraS3 TE 防撕裂实验记录 |
| `app/design.md` | xtrack App 层: 分层, 平台边界, 构建来源和依赖 |
| `app/status.md` | App 进度,已知限制和下一步 |
| `app/coding-conventions.md` | xtrack 代码风格 |
| `app/map-tiles.md` | 离线地图瓦片格式, PNG -> LVGL `.bin` 转换工具和 SD 卡目录要求 |
| `../components/shell/README.md` | 调试 shell 使用说明 |

## 代码与验证入口

- App 结构,目录与平台边界见 `docs/app/design.md`;BSP 分层见 `docs/bsp/design.md`.
- 示例结构和用法见 `examples/README.md`;验收结论记录在各板 truth table 的对应章节.
- 提交前检查: `tools/check.sh` (`CHECK_SIM=1` 同时构建 PC 模拟器, `CHECK_BUILD=1` 同时构建 root IDF 工程);主机测试: `tests/run_all.sh`;地图瓦片转换: `tools/convert_map_png_to_bin.py`, `tools/convert_map_tiles.py` (格式见 `docs/app/map-tiles.md`).
