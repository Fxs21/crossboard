# Examples

每个模块一个独立示例, 演示怎么用 BSP 的 public API 做一件具体的事. 用法和验收规则见 `AGENTS.md` §6; 每个例子打印关键数值供人工判断.

## 用法

```sh
cd examples

./build.sh <module> <auras3|aura|doers3|doer> [build|flash|monitor|...]

# 例:
./build.sh i2c   doer  build flash monitor
./build.sh ui    aura  build flash monitor
./build.sh shell doer  build flash monitor
```

换板会自动重置 `sdkconfig` 和 `build/`, 不需要手动 clean. AuraS3 通过板载 USB 直连时, `build.sh` 额外写入 `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`.

## 目录

| 示例 | 演示内容 |
|---|---|
| `i2c` | 扫描总线, 探测地址, 拿原生 I2C handle |
| `imu` | 读加速度/角速度/温度 |
| `rtc` | 读写时间, 检查走时 |
| `sdcard` | 挂载, 读写文件, 自动卸载 |
| `pmu` | VBUS/电池/充电/事件 |
| `gnss` | 读原始 NMEA 字节流 |
| `key` | 读按键瞬时电平 |
| `ui` | LVGL 界面 + 主循环 |
| `audio` | 播放, 录音, full-duplex |
| `camera` | 取帧并检查内容 |
| `shell` | 调试 REPL |

## 板级差异

示例不写 `#ifdef` 判板子, 按 `desc->present` 做运行态分支 (规则见 `AGENTS.md` §6); 各板支持矩阵见 `docs/bsp/capabilities.md`.

```c
const bsp_imu_desc_t *desc = bsp_imu_get_desc();
if (desc == NULL || !desc->present) {
    ESP_LOGI(TAG, "no IMU on this board");
    return;
}
```

## 结构

```
examples/
├─ build.sh          # 构建/烧录入口
├─ project.cmake     # 公共 CMake 脚手架 (共享根工程的 BSP 和 managed_components)
└─ <module>/
   ├─ CMakeLists.txt
   ├─ sdkconfig.defaults
   └─ main/
      ├─ CMakeLists.txt
      └─ example_<module>.c   # 唯一的源文件
```

一个示例只有一个 `.c` 文件, 从上往下读就是完整的用法. 不拆 helper 文件, 不引入额外抽象层.
