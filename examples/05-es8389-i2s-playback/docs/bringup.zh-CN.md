# 跑起来：手写 I2S 播放测试音

这个步骤只做一件事：把 `05-es8389-i2s-playback` 烧进 ESP32-S31-Korvo-1，让板载喇叭发出 1 kHz 测试音。

## 硬件

不用外接模块，直接使用开发板上的 ES8389、NS4150 功放和板载喇叭接口。

本次相关引脚：

```text
ES8389 I2C:
GPIO0 -> I2C SDA
GPIO1 -> I2C SCL

ES8389 I2S:
GPIO3 -> BCLK
GPIO4 -> LRCLK / WS
GPIO5 -> DOUT, ESP32-S31 到 ES8389 DAC

PA:
GPIO7 -> PA_CTRL, 控制 NS4150 功放使能
```

这版代码不使用 GPIO2 的 MCLK：

```text
GPIO2 / MCLK -> 不输出
```

这是本次修复的重点之一。

## 已验证环境

```text
Board:      ESP32-S31-Korvo-1 V1.1
Module:     ESP32-S31-WROOM-3
Port:       /dev/ttyUSB0
ESP-IDF:    v6.2
IDF_PATH:   $IDF_PATH
Target:     esp32s31
```

`esp32s31` 在这份 ESP-IDF 里还是 preview target，命令里要带 `--preview`。

## 进入工程

如果在开发工作目录里跑：

```bash
cd examples/05-es8389-i2s-playback
```

如果从笔记目录里的源码快照跑：

```bash
cd examples/05-es8389-i2s-playback
```

笔记快照没有带 `build/` 和 `managed_components/`。第一次编译时，IDF 会根据 `main/idf_component.yml` 拉取 `esp_codec_dev`。

## 加载 IDF 环境

```bash
source /path/to/esp-idf/export.sh
idf.py --version
```

本次实际使用：

```text
ESP-IDF v6.2
```

## 设置目标芯片

第一次进工程需要设置 target：

```bash
idf.py --preview set-target esp32s31
```

如果工程里已经有正确的 `sdkconfig`，这一步可以不重复执行。

## 编译

```bash
idf.py --preview build
```

本次编译通过，生成：

```text
build/i2s_audio_playback.bin
```

本次记录的大小：

```text
i2s_audio_playback.bin binary size 0x3f600 bytes.
Smallest app partition is 0x100000 bytes.
0xc0a00 bytes (75%) free.
```

## 烧录

```bash
idf.py --preview -p /dev/ttyUSB0 flash
```

如果想边烧录边看日志：

```bash
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

退出 monitor：

```text
Ctrl + ]
```

如果串口不是 `/dev/ttyUSB0`，先查一下：

```bash
ls -l /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```

## 正常现象

烧录后，板载喇叭会循环播放 1 kHz 测试音：

```text
响 5 秒
停 2 秒
再响 5 秒
再停 2 秒
...
```

听起来就是周期性的“嘟嘟嘟”。

串口里重点看这些日志：

```text
I2S STD TX: BCLK GPIO3, WS GPIO4, DOUT GPIO5, MCLK disabled, 48000 Hz stereo 16-bit
ES8389 DAC opened at 8-bit I2C address 0x20, PA GPIO7 active high, volume 65
Playing 1000 Hz stereo test tone for 5 seconds
Tone finished
```

如果能看到这些日志，并且喇叭有声音，这个 demo 就跑通了。

## 示波器参考

这版代码是 `48 kHz / 16-bit / stereo`，理论上可以看到：

```text
GPIO4 WS/LRCLK: 48 kHz
GPIO3 BCLK:     1.536 MHz = 48000 * 16 * 2
GPIO5 DOUT:     持续变化的音频数据
GPIO7 PA_CTRL:  3.3 V
GPIO2 MCLK:     不输出
```

实际波形会受示波器触发方式、探头接地、采样率影响。先看频率是否接近，再看数据脚是否有变化。

## 常见问题

没有声音，先确认烧录的是 05：

```bash
pwd
```

应该在：

```text
05-es8389-i2s-playback
```

或者：

```text
examples/05-es8389-i2s-playback
```

没有声音，再看 PA_CTRL：

```text
GPIO7 / PA_CTRL 应该是 3.3 V
```

如果 PA_CTRL 是低电平，NS4150 功放没有使能，喇叭不会出声。

没有声音，也看 I2S：

```text
GPIO3 BCLK 是否约 1.536 MHz
GPIO4 WS 是否约 48 kHz
GPIO5 DOUT 是否有持续数据变化
GPIO2 MCLK 是否没有输出
```

如果又出现了 MCLK、TDM、4 slot、16 kHz 这些现象，说明烧的不是这版修复后的代码。

编译时组件下载失败：

- 确认网络可用。
- 重新执行 `idf.py --preview build`。
- `esp_codec_dev` 由 `main/idf_component.yml` 管理，不需要手工拷贝到工程里。

串口被占用：

- 关闭其他 monitor。
- 重新插拔开发板。
- 再执行 `idf.py --preview -p /dev/ttyUSB0 flash`。
