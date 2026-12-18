# Examples

每个模块一个独立示例, 演示怎么用 BSP 的 public API 做一件具体的事.

示例不是测试: 它们不做断言, 不判 PASS/FAIL, 不生成验收结论. 每个例子跑起来会
打印关键数值, 你看着判断. 需要自动化判据时另外写, 不要往示例里加.

## 用法

```sh
cd examples

./build.sh <module> <auras3|aura|doers3|doer> [build|flash|monitor|...]

# 例:
./build.sh i2c   doer  build flash monitor
./build.sh ui    aura  build flash monitor
./build.sh shell doer  build flash monitor
```

换板会自动重置 `sdkconfig` 和 `build/`, 不需要手动 clean.

## 目录

| 示例 | 演示内容 | 关键约定 |
|---|---|---|
| `i2c` | 扫描总线, 探测地址, 拿原生句柄 | 应用要接自己的 I2C 器件必须走 `bsp_i2c_acquire()` |
| `imu` | 读加速度/角速度/温度 | `open()` 不保证首样本就绪, 先用 `is_data_ready()` |
| `rtc` | 读写时间, 检查走时 | `valid_out=false` 说明芯片掉过电, 时间不可信 |
| `sdcard` | 挂载, 读写文件, 自动卸载 | `close()` 会自动 unmount |
| `pmu` | VBUS/电池/充电/事件 | ADC 字段 open 后要轮询到稳定; 事件由 app 轮询 `get_events()`, 无回调 |
| `gnss` | 读原始 NMEA 字节流 | BSP 只给字节, 解析是应用层的事 |
| `key` | 读按键瞬时电平 | 不去抖, 无事件; 采样节奏由调用方定 |
| `ui` | LVGL 界面 + 主循环 | 唯一的界面示例; `bsp_ui_open` 与直接 open display/touch 互斥 |
| `audio` | 播放, 录音, full-duplex | 一次 open = 一个会话; LOOPBACK 是回采不是麦克风 |
| `camera` | 取帧并检查内容 | 帧要 `release_frame()` 之后才能再 capture |
| `shell` | 起一个调试 REPL | shell 是可选组件, 不在 BSP 里 |

## 板级差异

示例里不写 `#ifdef` 判板子, 而是按 `desc->present` 做运行态分支:

```c
const bsp_imu_desc_t *desc = bsp_imu_get_desc();
if (desc == NULL || !desc->present) {
    ESP_LOGI(TAG, "no IMU on this board");
    return;
}
```

当前各板缺什么:

- DoerS3 没有 `pmu` 和 `rtc` (走共享 stub, `present=false`)
- AuraS3 没有 `camera`, `gnss` 也没贴模组 (都走 stub)
- DoerS3 的 `camera` 需要 `CONFIG_BSP_ENABLE_CAMERA=y` 才编进来 (示例里已开)
- DoerS3 的 `audio` 不做 full-duplex (`supports_full_duplex=false`)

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

一个示例只有一个 `.c` 文件, 从上往下读就是完整的用法. 不拆 helper 文件,
不引入额外抽象层.
