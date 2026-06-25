# 跑起来：GMF 播放内置音频

这个步骤只关心一件事：用原厂 GMF 例程让 ESP32-S31-Korvo-1 的板载喇叭出声。

## 硬件

不用外接模块，直接使用开发板上的音频链路。

本次相关硬件连接：

```text
ES8389 I2C:
GPIO0 -> I2C SDA
GPIO1 -> I2C SCL

ES8389 I2S:
GPIO3 -> BCLK
GPIO4 -> LRCLK / WS
GPIO5 -> DOUT, ESP32-S31 到 ES8389 DAC
GPIO6 -> DIN,  ES8389 ADC 到 ESP32-S31

PA:
GPIO7 -> PA_CTRL, 控制 NS4150 功放使能
```

这次原厂配置没有让 ESP32-S31 输出 MCLK：

```text
MCLK -> -1
mclk_enabled -> false
```

这是本次验证最关键的差异点。

## 已验证环境

```text
Board:      ESP32-S31-Korvo-1 V1.1
Module:     ESP32-S31-WROOM-3
Port:       /dev/ttyUSB0
ESP-IDF:    v6.1-dev-5769-gfb14a3e7f45
IDF_PATH:   $IDF_PATH
Target:     esp32s31
GMF:        https://github.com/espressif/esp-gmf
```

`esp32s31` 在这份 ESP-IDF 里还是 preview target，命令里要带 `--preview`。

## 创建验证目录

从工作区根目录开始：

```bash
cd /path/to/esp32s31-workspace
mkdir -p 06-gmf-es8389-playback
git clone --depth 1 https://github.com/espressif/esp-gmf.git 06-gmf-es8389-playback/esp-gmf
```

进入例程：

```bash
cd gmf-work/06-gmf-es8389-playback/esp-gmf/gmf_examples/basic_examples/pipeline_play_embed_music
```

## 加载 IDF 环境

```bash
source /path/to/esp-idf/export.sh
idf.py --version
```

预期版本：

```text
ESP-IDF v6.1-dev-5769-gfb14a3e7f45
```

## 设置目标芯片

```bash
idf.py --preview set-target esp32s31
```

## 选择开发板

这里要用 GMF / board manager 里的板级适配。

一开始容易写错成：

```bash
idf.py --preview bmgr -b esp32_s31_korvo_1
```

这个名字不对。实际可用的板名是：

```bash
idf.py --preview bmgr -b esp32_s31_korvo1
```

执行成功后，工程下会生成：

```text
components/gen_bmgr_codes/
```

同时会下载 `esp_board_manager`、`esp_codec_dev` 等 managed components。

## 编译

```bash
idf.py --preview build
```

本次编译通过，生成：

```text
build/play_embed_music.bin
```

本次记录的大小：

```text
play_embed_music.bin binary size 0x188ee0 bytes.
Smallest app partition is 0x300000 bytes.
0x177120 bytes (49%) free.
```

编译过程中可能看到一些 Kconfig warning，只要最后出现 `build/play_embed_music.bin`，并且没有 `FAILED`，就可以继续烧录。

## 烧录和查看日志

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

烧录后，板载喇叭会播放一段内置音频。实测已经可以正常听到声音。

串口里重点看这些日志：

```text
Project name:     play_embed_music
PERIPH_I2S: I2S[0] STD,  TX, ws: 4, bclk: 3, dout: 5, din: 6
DEV_AUDIO_CODEC: DAC is ENABLED
PERIPH_GPIO: Initialize success, pin: 7, set the default level: 0
ES8389: Work in Slave mode
DEV_AUDIO_CODEC: Successfully initialized codec: audio_dac
Adev_Codec: Open codec device OK
ESP_GMF_EMBED_FLASH: The read item is 1, embed://tone/1
ESP_GMF_EVENT_STATE_FINISHED
```

`ESP_GMF_EVENT_STATE_FINISHED` 表示内置音频已经播放完成。

## 原厂 board manager 的关键配置

配置文件位置：

```text
managed_components/espressif__esp_board_manager/boards/esp32_s31_korvo1/
```

`board_peripherals.yaml` 里音频输出是：

```yaml
i2s_audio_out:
  type: i2s
  role: master
  format: std-out
  config:
    sample_rate_hz: 48000
    data_bit_width: 16
    slot_mode: I2S_SLOT_MODE_STEREO
    slot_mask: I2S_STD_SLOT_BOTH
    ws_width: 16
    pins:
      mclk: -1
      bclk: 3
      ws: 4
      dout: 5
      din: 6
```

`board_devices.yaml` 里 ES8389 DAC 是：

```yaml
audio_dac:
  chip: es8389
  type: audio_codec
  config:
    adc_enabled: false
    dac_enabled: true
    dac_max_channel: 2
    dac_channel_mask: "11"
    mclk_enabled: false
  peripherals:
    - name: gpio_pa_control
      gain: 6
      active_level: 1
    - name: i2s_audio_out
    - name: i2c_master
      address: 0x20
      frequency: 400000
```

这里的 `address: 0x20` 是 8-bit I2C 地址。换成常见 7-bit 写法就是 `0x10`，和前面 I2C 扫描结果能对上。

## 这次验证说明了什么

硬件链路是好的：

- ES8389 可以通过 I2C 初始化。
- ES8389 DAC 可以输出音频。
- GPIO7 可以控制 NS4150 功放。
- NS4150、喇叭、电源链路正常。

之前手写 `05-es8389-i2s-playback` 没声音，优先怀疑软件初始化方式不对，而不是硬件坏了。

尤其要注意：原厂适配走的是 `std-out`，并且没有输出 MCLK。后续如果继续自己写 I2S / ES8389 初始化，应该先对齐这套原厂配置，再做裁剪。

## 常见问题

没有声音：

- 确认执行过 `idf.py --preview bmgr -b esp32_s31_korvo1`。
- 确认烧录的是 `pipeline_play_embed_music`，不是之前的 `05-es8389-i2s-playback`。
- 确认日志里有 `Successfully initialized codec: audio_dac`。
- 确认日志里有 `Adev_Codec: Open codec device OK`。
- 确认喇叭接在板载扬声器接口，音量不要太低。

板名报错：

```text
esp32_s31_korvo_1
```

这个名字不对，应该使用：

```text
esp32_s31_korvo1
```

串口被占用：

- 关闭其他 monitor。
- 重新插拔开发板。
- 再执行 `idf.py --preview -p /dev/ttyUSB0 flash monitor`。

看到 `gpio: conflict found for GPIO[7]`：

本次实测不影响播放。日志里后续已经成功初始化 `audio_dac` 并播放完成。
