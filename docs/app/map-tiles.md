# 离线地图瓦片转换

本文档说明如何把 X-Track 的 PNG 瓦片转换成 AuraS3 与 PC 模拟器共用的 LVGL 二进制瓦片 (`.bin`). 地图页的数据流和显示逻辑见 `docs/app/design.md` 的离线地图一节.

## 1. 瓦片目录结构

源 PNG 和转换后的 `.bin` 使用相同的层级, 只是扩展名不同:

```text
<root>/
  <level>/
    <tileX>/
      <tileY>.png     # 源 PNG (输入)
      <tileY>.bin     # LVGL 二进制瓦片 (输出)
```

- `<level>` 是缩放级别 (z), 当前数据集 `wuhan-level18` 包含 `0..18` 全部 19 级.
- `<tileX>` / `<tileY>` 是该级别下的 X/Y 瓦片索引, 对应 MapConv 的 `x / 256` 和 `y / 256`.
- 源数据按 WGS84 解释; 如果瓦片是 GCJ-02 坐标系, 需要在 `hal_map` 侧把 `wgs84` 设为 0 做坐标变换.
- 单张瓦片均为 256x256 PNG. 检查过 669,507 张源图: 绝大多数为调色板 PNG, 少数 RGBA 但 alpha 全为 255, 因此统一转 RGB565 不丢透明度.

### 存放位置

| 使用方 | 目录 |
|---|---|
| SD 卡 (AuraS3) | `/sdcard/MAP/<level>/<tileX>/<tileY>.bin` (无城市层级) |
| PC 模拟器 | `SIM_MAP_DIR` 指定的目录, 默认仓库根下的 `map/wuhan-level18` |

两者内部层级相同, 所以 SD 卡上的 `MAP` 目录可以原样拷贝给模拟器 (`SIM_MAP_DIR=/path/to/MAP`), 或把模拟器默认目录指向同一个根.

## 2. 转换格式: LVGL 9 二进制图像 (RGB565 + LZ4)

每张 `.bin` 文件 = 12 字节 `lv_image_header_t` + 12 字节压缩头 + LZ4 数据, 小端序.

```text
offset  size  内容
0       1     magic = 0x19 (LV_IMAGE_HEADER_MAGIC)
1       1     cf = 0x12 (LV_COLOR_FORMAT_RGB565)
2       2     flags = 0x0008 (LV_IMAGE_FLAGS_COMPRESSED)
4       2     w = 256
6       2     h = 256
8       2     stride = w * 2 = 512
10      2     reserved = 0
12      4     compressed method = 0x02 (LZ4)
16      4     compressed_size (不含这 12 字节头)
20      4     decompressed_size = w * h * 2 = 131072
24      N     LZ4 block 数据 (原始解压大小 131072 字节)
```

- **像素格式 RGB565**: 每个源像素 (R,G,B) 量化为 `(R>>3)<<11 | (G>>2)<<5 | (B>>3)`, 2 字节小端. 没有使用 dither.
- **压缩 LZ4**: 使用 python `lz4.block.compress(data, store_size=False)`, 与 LVGL 的 `LZ4_decompress_safe` 兼容; 不开启 RLE.
- **透明度**: 不保留 alpha. 实测源图没有有意义的透明像素 (RGBA 图的 alpha 全为 255), RGB565 与白底地图显示一致.
- 转换结果与 LVGL 官方 `scripts/LVGLImage.py --ofmt BIN --cf RGB565 --compress LZ4` 的文件头一致; 个别像素的差异来自官方脚本按 RGBA 路径做 alpha 预乘, 这组无透明度的源图用直接 RGB565 即可.

### 板侧 LVGL 需要的开关 (Kconfig)

板侧通过 `sdkconfig.defaults` 打开内置 bin 解码器. 这些开关已写入 `sdkconfig.defaults`, 重新生成工程时会带入:

```kconfig
CONFIG_LV_USE_CLIB_MALLOC=y          # 解码缓冲走 libc malloc -> PSRAM, 256x256 瓦片约需 128 KB
CONFIG_LV_USE_FS_POSIX=y             # 通过 POSIX FS 读 /sdcard
CONFIG_LV_FS_POSIX_LETTER=65         # 'A', 对应路径前缀 "A:/sdcard/..."
CONFIG_LV_FS_POSIX_PATH=""
CONFIG_LV_FS_POSIX_CACHE_SIZE=0
CONFIG_LV_BIN_DECODER_RAM_LOAD=y     # 内置 bin decoder 需要整图解码到 RAM
CONFIG_LV_USE_LZ4=y
CONFIG_LV_USE_LZ4_INTERNAL=y
CONFIG_LV_USE_RLE=y                  # bin decoder 的 vendored 源码要求至少一种解压方法; RLE 一并打开
CONFIG_LV_CACHE_DEF_SIZE=2097152     # 2 MB 图片缓存
CONFIG_LV_IMAGE_HEADER_CACHE_DEF_CNT=32
```

注意:

- `CONFIG_LV_USE_CLIB_MALLOC=y` 会使 `CONFIG_LV_USE_MEM_MONITOR` 自动失效 (它依赖内置内存池); `main/main.c` 已用 `#if LV_USE_MEM_MONITOR` 保护 `lv_sysmon_hide_memory()` 调用.
- LVGL 9.5 的 `managed_components/lvgl__lvgl/src/libs/bin_decoder/lv_bin_decoder.c` 中 `decompress_image()` 有一条 `LV_LOG_WARN` 格式串与参数类型不匹配, ESP-IDF 的 `-Werror` 会报 `-Werror=format=`; 该告警只在 LVGL bin 解码器实际被编译时出现, 且修复依赖本地 `managed_components/lvgl__lvgl/env_support/cmake/esp.cmake` 的 patch (该目录被 `.gitignore` 忽略). 重新拉取 LVGL 后需自行重新应用该 patch, 或在该组件 CMake 选项中定向加 `-Wno-error=format`; 不要把全局 `-Wno-error` 写进工程.
- 模拟器在 `sim/lv_conf.h` 已打开 `LV_BIN_DECODER_RAM_LOAD`, `LV_USE_LZ4_INTERNAL`, `LV_CACHE_DEF_SIZE`, `LV_USE_LODEPNG 0`; `sim/hal/hal_map.c` 直接读 `.bin` 扩展名, 无需再改扩展名.

## 3. 转换工具

仓库有两个语义相同的转换脚本:

- `tools/convert_map_png_to_bin.py`: 递归扫描 `--root` (默认 `map/wuhan-level18`) 下的全部 PNG, 默认**原地**在每张 PNG 旁写出同名 `.bin` (`<level>/<tileX>/<tileY>.bin`), 源 PNG 保持不变; 用 `--output-dir` 可改为输出到另一目录树, 用 `--overwrite` 可重新生成已存在的 `.bin` (默认只跳过头部校验通过的完整 `.bin`, 损坏或截断的文件会重新生成)。
- `tools/convert_map_tiles.py`: 按 `--src` / `--dst` 显式指定输入输出根目录, 支持 `--levels` 过滤级别; 适合把某个级别的瓦片写到 SD 卡 `MAP` 或模拟器目录。

两个脚本都需要 `pillow`, `numpy`, `lz4` (`pip install pillow numpy lz4`), 且只读 PNG、只写 `.bin`。

### 推荐用法: 原地写回 `map/wuhan-level18`

```sh
# 先 dry-run 确认会处理多少张瓦片
python3 tools/convert_map_png_to_bin.py --dry-run

# 原地把 map/wuhan-level18 里所有 PNG 转成同名 .bin (与 PNG 同目录)
python3 tools/convert_map_png_to_bin.py

# 已存在 .bin 全部重新生成
python3 tools/convert_map_png_to_bin.py --overwrite
```

原地转换后的目录同时包含 `.png` 和 `.bin`, 例如:

```text
map/wuhan-level18/16/53576/26913.png   # 源 PNG (保留)
map/wuhan-level18/16/53576/26913.bin   # 生成的 LVGL RGB565+LZ4 瓦片
```

模拟器读取 `.bin`, 所以 `SIM_MAP_DIR=map/wuhan-level18` 即可直接使用原地转换结果; 板侧把 `map/wuhan-level18` 下的 `.bin` 按 `<level>/<tileX>/<tileY>.bin` 拷贝到 SD 卡的 `/sdcard/MAP`。脚本使用 `os.replace` 原子写入, 转换失败会打印 `ERR` 并返回非 0, 结束时输出 `DONE ok=... skip=... fail=...`。

### 输出到指定目录


```sh
pip install pillow numpy lz4

# 把 wuhan-level18 的 0-18 级 PNG 转成 .bin 并写到 SD 卡 E:\MAP
python tools/convert_map_tiles.py --src D:/private/map/wuhan-level18 \
    --dst E:/MAP --levels 0-18 --jobs 12

# 只查看将处理多少张瓦片, 不写文件
python tools/convert_map_tiles.py --src D:/private/map/wuhan-level18 \
    --dst E:/MAP --levels 0-18 --dry-run
```

参数:

| 参数 | 说明 |
|---|---|
| `--src` | 源 PNG 根目录 (`<level>/<tileX>/<tileY>.png`) |
| `--dst` | 输出根目录, 会按相同 `<level>/<tileX>` 创建子目录并写出 `<tileY>.bin` |
| `--levels` | 逗号分隔的级别或范围, 如 `0-18` (默认) / `12,16,18` |
| `--jobs` | 并行进程数, 默认 `min(12, cpu_count)` |
| `--dry-run` | 只统计任务和瓦片数, 不写文件 |

行为:

- 已存在且头部校验通过的 `.bin` 会跳过 (幂等, 可中断后重跑); 截断/损坏文件会重新生成. 写入走临时文件 + rename, 失败不会留下半截 `.bin`.
- 不修改、不删除源 PNG; 只读源目录, 只写目标目录.
- 转换失败会打印 `ERR` 并以非 0 退出, 成功输出 `DONE ok=... skip=... fail=...`.
- 脚本使用 Pillow 解码 PNG, numpy 做 RGB565 量化, python-lz4 做块压缩; 每张 256x256 约 37 ms 单核, 12 进程并行约 140 张/秒.

实测数据 (Windows, 12 进程写 USB SD 卡 FAT32, 32 KB 簇):

| 项 | 数据 |
|---|---|
| 源 PNG | 669,507 张 (0-18 级), 约 1.59 GB 净字节 |
| 转换后 `.bin` | 669,507 张, 净字节约 2.56 GB |
| SD 卡占用 | 约 22.1 GB (FAT32 每文件至少占 1 个 32 KB 簇) |
| 转换耗时 | 约 77 分钟 (受 USB SD 写小文件速度限制, 约 4-5 ms/文件) |

写入 SD 卡后可以这样抽查:

```sh
# 文件总数与各级数量 (PowerShell)
Get-ChildItem E:\MAP -Recurse -File | Group-Object { $_.Directory.Parent.Name } |
    Sort-Object Name | Select-Object Name,Count

# 抽样检查文件头 (Python): magic=0x19 cf=0x12 flags=0x08 w=h=256 method=2
python - <<'PY'
import struct, glob
f = glob.glob('E:/MAP/16/*/*.bin')[0]
d = open(f, 'rb').read(24)
print(struct.unpack('<BBHHHHHIII', d), f)
PY
```

## 4. SD 卡要求

- 文件系统必须为 FAT32: ESP-IDF 的 FatFS 配置 `FF_FS_EXFAT=0`, exFAT 卡无法挂载.
- 容量: 全量 0-18 级 `.bin` 在 FAT32 32 KB 簇下约占 22 GB; 建议卡容量 >= 32 GB, 剩余空间留 1 GB 以上.
- 目录名固定为 SD 卡根下的 `MAP`, 板侧 `main/hal_map.c` 硬编码为 `/sdcard/MAP`; 不需要 `SystemSave.json` 或任何索引/清单文件 (当前 xtrack 不读取上游的 `SystemSave.json`).
- 源瓦片坐标默认 WGS84 (`hal_map_get_info()` 返回 `wgs84=1`); 模拟器可用 `SIM_MAP_WGS84=0` 切到 GCJ-02. 板侧 `main/hal_map.c` 的 `s_wgs84` 当前固定为 `true`, 换成 GCJ-02 瓦片需要改这一个常量.

## 5. 模拟器如何使用同一份数据

模拟器读 `.bin` 的路径与板子一样:

```sh
# 方式一: 通过环境变量指定目录 (层级为 <root>/<level>/<tileX>/<tileY>.bin)
SIM_MAP_DIR=/home/chauncey/esp/maps/MAP ./sim/build/lvgl-sim

# 方式二: 默认目录 map/wuhan-level18 下放 .bin (或用软链接指向 bin 目录)
./sim/build/lvgl-sim
```

如果希望模拟器继续直读原始 PNG (不转 `.bin`), 令 `sim/hal/hal_map.c` 在 `.bin` 不存在时回退 `.png`, 并在 `sim/lv_conf.h` 同时打开 `LV_USE_LODEPNG`. 两种做法都只影响 PC 后端, 板侧始终读 `.bin`.
