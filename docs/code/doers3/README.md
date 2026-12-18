# DoerS3 例程参考

立创实战派 ESP32-S3 官方例程包中与 BSP 直接对照的 `01`~`08`, 提取自 `jlc_szp_doers3_examples.zip`; 整包 (`09`~`14`) 未入库, 来源见 `docs/hw/boards/doers3/README.md`. 复测期间逐模块核对, 核对完毕的例程从 `docs/code/` 删除, 差异结论见 `docs/hw/boards/doers3/truth_table.md` §5.

| 例程 | 内容 | 对应 BSP 能力 | 状态 |
|---|---|---|---|
| `04-audio_es7210` | ES7210 录音 | `bsp_audio` | 目录保留, 待复测 |
| `05-audio_es8311` | ES8311 播放 | `bsp_audio` | 目录保留, 待复测 |

已核对删除: `01-boot_key`(`bsp_key`), `02-attitude`(`bsp_imu`), `03-micro_sd`(`bsp_sdcard`), `06-lcd`(`bsp_display`), `07-lcd_camera`(`bsp_camera`), `08-lcd_lvgl`(`bsp_touch`, `bsp_ui`).

约定:

- 板厂例程里的 `main/esp32_s3_szp.c` 是板级封装, 是 board port 的对照实现 (指板厂原始工程, 不是本仓库的 `main/`).
- 提取时保留例程源码和运行需要的资源 (当前剩余 `05-audio_es8311/main/canon.pcm`), 不保留 `sdkconfig`, `build/` 和 `managed_components/`.
- 例程依赖的 `espressif/es7210`, `espressif/es8311` 等组件在各自 `main/idf_component.yml` 中声明, 构建时由 Component Manager 拉取.
- 上游整包未附 LICENSE 文件; 原始 zip 已删除, 需要时从官方来源重新下载.
