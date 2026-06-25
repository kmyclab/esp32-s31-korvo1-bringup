# 先跑起来

## 1. 硬件连接

开发板通过 USB 接到电脑。

本次验证使用的串口是：

```bash
/dev/ttyUSB0
```

板子上的待测按键：

```text
SW3 / SW4 / SW5 / SW6
```

原理图对应关系：

```text
SW3/SW4/SW5/SW6
        |
        v
电阻分压网络
        |
        v
BT_ARRAY_ADC
        |
        v
GPIO42
        |
        v
ESP32-S31 ADC1 channel 0
```

## 2. 进入工程目录

从笔记目录里的工程副本编译：

```bash
cd examples/03-adc-buttons
```

加载 ESP-IDF 环境：

```bash
source /path/to/esp-idf/export.sh
```

## 3. 编译

`esp32s31` 在当前 ESP-IDF 里是 preview target，所以命令里要带 `--preview`。

第一次编译前设置 target：

```bash
idf.py --preview set-target esp32s31
```

编译：

```bash
idf.py --preview build
```

编译成功时能看到类似输出：

```text
Generated .../build/adc_buttons.bin
adc_buttons.bin binary size ... Smallest app partition is 0x100000 bytes. ... free.
```

## 4. 烧录并打开串口

```bash
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

如果串口不是 `/dev/ttyUSB0`，先看一下：

```bash
ls /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```

退出 monitor：

```text
Ctrl + ]
```

## 5. 预期现象

程序启动后会打印：

```text
adc_buttons: ESP32-S31-Korvo-1 ADC button scan
adc_buttons: BT_ARRAY_ADC is connected to GPIO42 -> ADC unit 1 channel 0
adc_buttons: Using ADC_ATTEN_DB_0 because ESP32-S31 ADC currently exposes one attenuation level
adc_buttons: Press SW3/SW4/SW5/SW6 one by one
```

无按键时：

```text
adc_buttons: GPIO42 raw=   0 voltage=   0 mV button=NONE
```

依次按下按键，能看到类似输出：

```text
adc_buttons: GPIO42 raw=1813 voltage=1461 mV button=SW3
adc_buttons: GPIO42 raw=1367 voltage=1101 mV button=SW4
adc_buttons: GPIO42 raw= 845 voltage= 680 mV button=SW5
adc_buttons: GPIO42 raw= 309 voltage= 249 mV button=SW6
adc_buttons: GPIO42 raw=   0 voltage=   0 mV button=NONE
```

按键松开后会回到 `button=NONE`。

## 6. 已知现象

### `ADC calibration unavailable`

日志里可能出现：

```text
ADC calibration unavailable, voltage will be estimated from raw value
```

这不是失败。当前目标下 ADC 校准方案不可用，demo 会用 raw 值按比例估算电压。按键识别依赖的是分压档位，不依赖绝对精密电压。

### 不能用 `ADC_ATTEN_DB_12`

一开始如果写成：

```c
#define BUTTON_ADC_ATTEN ADC_ATTEN_DB_12
```

运行时会报：

```text
adc_oneshot_config_channel(...): invalid attenuation
```

原因是当前 ESP-IDF 的 `esp32s31` SoC capability 里 `SOC_ADC_ATTEN_NUM` 是 `1U`，驱动只接受 `ADC_ATTEN_DB_0`。这个 demo 已经按当前驱动能力改成 `ADC_ATTEN_DB_0`。

### 按键识别不准

先看串口里的 `voltage`：

```text
GPIO42 raw=1367 voltage=1101 mV button=SW4
```

如果某个按键电压明显落在相邻档位，可以修改 `main/adc_buttons_main.c` 里的阈值表：

```c
static const button_level_t s_button_levels[] = {
    {"SW6", 100, 465},
    {"SW5", 465, 890},
    {"SW4", 890, 1280},
    {"SW3", 1280, 2200},
};
```

阈值一般取两个按键典型电压的中点。
