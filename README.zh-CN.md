# ESP32-S31-Korvo-1 Bring-Up

ESP32-S31-Korvo-1 开发板的 ESP-IDF 实测例程和硬件笔记。

这个项目的定位是可复现的板级 bring-up cookbook：每个案例都是一个小型 ESP-IDF 工程，案例目录下自带中英文说明。重点记录真实硬件行为、板级坑点和可复制的代码。

[English](README.md)

![ESP32-S31-Korvo-1 board](assets/photos/esp32-s31-korvo1-board-top.jpg)

## 亮点

- ES8389 + NS4150 板载喇叭播放已跑通。
- 蓝牙 A2DP Sink 已跑通，手机音乐可以从板载喇叭播放。
- 使用 ESP-GMF board manager 验证了原厂音频链路。
- 手写 I2S 播放例程记录了 ES8389 无声问题和修复路径。
- 已覆盖 WS2812、ADC 按键、I2C 扫描等基础外设。
- 每个案例目录下放对应中英文文档，方便单独复制。

## 已验证硬件

```text
Board:  ESP32-S31-Korvo-1 V1.1
Module: ESP32-S31-WROOM-3
Codec:  ES8389
PA:     NS4150
Target: esp32s31
```

这是一块面向 smart audio 和 HMI 应用的多媒体开发板，包含双麦克风、扬声器输出、microSD、4.3 寸 LCD 子板接口和 DVP 摄像头接口。

当前 ESP-IDF 中 `esp32s31` 仍是 preview target，命令通常需要 `--preview`。

## 板卡资源

![ESP32-S31-Korvo-1 board resources](assets/diagrams/esp32-s31-korvo1-board-resources.png)

更多照片：

- [包装盒实拍](assets/photos/esp32-s31-korvo1-box.jpg)
- [出厂 demo 运行效果](assets/photos/esp32-s31-korvo1-factory-demo.jpg)
- [开发板正面实拍](assets/photos/esp32-s31-korvo1-board-top.jpg)

## 快速开始

```bash
source /path/to/esp-idf/export.sh
cd examples/05-es8389-i2s-playback
idf.py --preview set-target esp32s31
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

串口按实际情况替换。

## 案例状态

| 编号 | 案例 | 状态 | 说明 |
| --- | --- | --- | --- |
| 01 | [Hello World](examples/01-hello-world) | 已验证 | ESP-IDF 基础编译、烧录、monitor |
| 02 | [WS2812 RGB LED](examples/02-ws2812-rgb-led) | 已验证 | GPIO37 |
| 03 | [ADC Buttons](examples/03-adc-buttons) | 已验证 | GPIO42 |
| 04 | [I2C Device Scan](examples/04-i2c-device-scan) | 已验证 | ES8389 7-bit 地址 0x10 |
| 05 | [ES8389 I2S Playback](examples/05-es8389-i2s-playback) | 已验证 | 手写 STD I2S 播放，关闭 MCLK |
| 06 | [GMF ES8389 Playback](examples/06-gmf-es8389-playback) | 已验证 | 原厂 GMF board manager 音频链路 |
| 07 | [GMF A2DP Sink](examples/07-gmf-a2dp-sink) | 已验证 | 手机蓝牙音乐播放 |

## 文档

- [开发板概览](docs/board-overview.zh-CN.md)
- [引脚表](docs/pinout.zh-CN.md)
- [音频系统](docs/audio-system.zh-CN.md)
- [音频排障](docs/troubleshooting-audio.zh-CN.md)
- [路线图](docs/roadmap.zh-CN.md)

英文版本使用不带 `.zh-CN` 的文件名。

## 目录结构

```text
.
+-- docs/       板级通用资料
+-- examples/   可运行 ESP-IDF 案例，每个案例自带说明
```

每个案例自包含：

```text
examples/05-es8389-i2s-playback/
+-- README.md
+-- README.zh-CN.md
+-- docs/
+-- CMakeLists.txt
`-- main/
```

## 说明

- 不提交生成的 `build/` 目录。
- managed components 由 ESP-IDF 构建时自动下载。
- GMF 案例目录是源码快照，方便阅读。要完全复现构建，请按案例文档进入完整 `esp-gmf` 工作区并执行 board manager 命令。

## 许可证

MIT。
