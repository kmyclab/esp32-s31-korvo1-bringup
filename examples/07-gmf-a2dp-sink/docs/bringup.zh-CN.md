# 跑起来：手机连接 A2DP 播放音乐

这个步骤只关心一件事：让手机找到开发板蓝牙，连接后能从板载喇叭播放手机音乐。

## 硬件

不用外接模块，直接使用 ESP32-S31-Korvo-1 板载音频链路。

音频输出链路：

```text
手机
  |
  | Classic Bluetooth / A2DP
  v
ESP32-S31
  |
  | I2S STD TX
  v
ES8389 DAC
  |
  v
NS4150 功放
  |
  v
板载喇叭接口
```

相关引脚：

```text
GPIO0 -> I2C SDA
GPIO1 -> I2C SCL
GPIO3 -> I2S BCLK
GPIO4 -> I2S LRCLK / WS
GPIO5 -> I2S DOUT
GPIO6 -> I2S DIN
GPIO7 -> PA_CTRL
```

## 已验证环境

```text
Board:      ESP32-S31-Korvo-1 V1.1
Module:     ESP32-S31-WROOM-3
Port:       /dev/ttyUSB0
ESP-IDF:    v6.1-dev-5769-gfb14a3e7f45
IDF_PATH:   $IDF_PATH
Target:     esp32s31
GMF:        https://github.com/espressif/esp-gmf
BT name:    ESP32S31_A2DP
```

`esp32s31` 在这份 ESP-IDF 里还是 preview target，命令里要带 `--preview`。

## 创建验证目录

从工作区根目录开始：

```bash
cd /path/to/esp32s31-workspace
mkdir -p 07-gmf-a2dp-sink
git clone --depth 1 https://github.com/espressif/esp-gmf.git 07-gmf-a2dp-sink/esp-gmf
```

进入例程：

```bash
cd gmf-work/07-gmf-a2dp-sink/esp-gmf/packages/esp_bt_audio/examples/bt_audio
```

## 本次做过的本地改动

为了让手机端更容易找到设备，本次把蓝牙名固定成：

```text
ESP32S31_A2DP
```

对应代码在 `main/main.c`：

```c
#define BT_UI_DEVICE_NAME             "ESP32S31_A2DP"
```

并且在 Bluedroid host 配置里直接使用这个名字：

```c
esp_bt_audio_host_bluedroid_cfg_t host_cfg = ESP_BT_AUDIO_HOST_BLUEDROID_CFG_DEFAULT();
snprintf(host_cfg.dev_name, sizeof(host_cfg.dev_name), "%s", BT_UI_DEVICE_NAME);
ESP_LOGI(TAG, "Bluetooth device name: %s", host_cfg.dev_name);
host_config = &host_cfg;
```

本次还新增了一个专门用于 A2DP Sink 的配置文件：

```text
sdkconfig.defaults.esp32s31.a2dp_sink
```

这个配置文件做了几件事：

- 使用 16MB flash。
- 使用 `partitions_esp32s31.csv`，app 分区足够大。
- 启用 Classic Bluetooth / Bluedroid。
- 启用 A2DP Sink 和 AVRCP。
- 关闭 LE Audio。
- 关闭本轮不需要的屏幕 UI。

## 加载 IDF 环境

```bash
source /path/to/esp-idf/export.sh
idf.py --version
```

预期版本：

```text
ESP-IDF v6.1-dev-5769-gfb14a3e7f45
```

## 选择配置文件

每次打开新 shell 后，先设置：

```bash
export SDKCONFIG_DEFAULTS=sdkconfig.defaults.esp32s31.a2dp_sink
```

如果忘了这一步，可能会走原厂默认的 S31 classic 配置。那个配置默认带屏幕 UI，并且在当前 board manager 版本下会触发 board manager managed symbol 冲突。

## 设置目标和开发板

```bash
idf.py --preview set-target esp32s31
idf.py --preview bmgr -b esp32_s31_korvo1
```

`bmgr` 成功后，工程下会生成：

```text
components/gen_bmgr_codes/
```

如果看到 board manager 自动修复一些 `CONFIG_ESP_BOARD_*` 符号，这是正常的。它会把 ESP32-S31-Korvo-1 需要的 I2S、I2C、GPIO、audio codec 等支持项补齐。

## 编译

```bash
idf.py --preview build
```

本次编译通过，生成：

```text
build/bt_audio.bin
```

本次记录的大小：

```text
bt_audio.bin binary size 0x2a1800 bytes.
Smallest app partition is 0x800000 bytes.
0x55e800 bytes (67%) free.
```

这个例程依赖比较多，第一次编译会比较久。

## 烧录和查看日志

```bash
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

退出 monitor：

```text
Ctrl + ]
```

如果串口不是 `/dev/ttyUSB0`：

```bash
ls -l /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```

## 手机连接

打开手机蓝牙，搜索：

```text
ESP32S31_A2DP
```

连接成功后，在手机音乐播放器里播放音乐。实测可以正常从开发板喇叭输出。

## 正常日志

启动后先看音频 codec 初始化：

```text
PERIPH_I2S: I2S[0] STD,  TX, ws: 4, bclk: 3, dout: 5, din: 6
ES8389: Work in Slave mode
DEV_AUDIO_CODEC: Successfully initialized codec: audio_dac
Adev_Codec: Open codec device OK
```

再看蓝牙名和 A2DP Sink：

```text
BT_AUD_EXAMPLE: Bluetooth device name: ESP32S31_A2DP
BT_AUD_A2D_SINK: A2DP sink: initialized
BT_AUD_HOST: Setting bluedroid scan mode: connectable true, discoverable true
```

看到这几行，手机端就应该能搜到 `ESP32S31_A2DP`。

手机开始播放后，通常会看到 stream 状态和 pipeline 运行相关日志，例如：

```text
Stream state changed
Prepare bt to codec pipeline
[bt2codec pipeline] state
```

## 已知现象

启动时可能看到 SD 卡和触摸相关错误：

```text
Failed to initialize device: fs_sdcard
No LCD touch found on I2C bus
Failed to initialize device: lcd_touch
```

这次 A2DP Sink 播放不依赖 SD 卡，也不依赖触摸屏。实测这些日志不影响手机连接和音乐播放。

也可能看到：

```text
gpio: conflict found for GPIO[7]
```

本次不影响 PA 使能和播放。

## 常见问题

手机搜不到蓝牙：

- 确认烧录的是 `07-gmf-a2dp-sink` 下的 `bt_audio`。
- 确认日志里有 `Bluetooth device name: ESP32S31_A2DP`。
- 确认日志里有 `connectable true, discoverable true`。
- 手机蓝牙页面下拉刷新，或者关闭再打开蓝牙。
- 如果手机之前配对过旧名字，删除旧配对记录后重新搜索。

连接后没有声音：

- 确认手机媒体音量不是 0。
- 确认手机把音频输出切到了 `ESP32S31_A2DP`。
- 确认串口有 `A2DP sink: initialized`。
- 确认音频 codec 有 `Adev_Codec: Open codec device OK`。
- 先用第 06 篇 GMF 内置音频例程确认 ES8389/功放/喇叭链路仍然正常。

编译失败，提示 board manager managed symbol：

- 不要用 `sdkconfig.defaults.esp32s31.classic` 直接编译本轮测试。
- 使用本次新增的配置：

```bash
export SDKCONFIG_DEFAULTS=sdkconfig.defaults.esp32s31.a2dp_sink
```

然后重新执行：

```bash
rm -rf build sdkconfig
idf.py --preview set-target esp32s31
idf.py --preview bmgr -b esp32_s31_korvo1
idf.py --preview build
```
