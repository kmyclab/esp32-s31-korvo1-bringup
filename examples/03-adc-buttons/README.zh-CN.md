# 03 ADC 按键阵列测试

本节测试 ESP32-S31-Korvo-1 板子上的四个功能按键 `SW3`、`SW4`、`SW5`、`SW6`。

这几个按键不是 4 根独立 GPIO，而是通过一组电阻分压接到同一根 ADC 信号线上。按下不同按键时，ADC 会读到不同电压，软件再按电压区间识别具体按键。

## 文件

```text
03-adc-buttons/
├── adc_buttons/                 # 可直接编译烧录的 ESP-IDF 工程
└── tutorials/
    └── zh/
        ├── README.md            # 本页
        ├── bringup.md           # 先跑起来
        └── code_walkthrough.md  # 理解代码
```

## 建议阅读顺序

1. 先看 [bringup.md](bringup.md)，把工程烧录到板子上，确认按键能识别。
2. 再看 [code_walkthrough.md](code_walkthrough.md)，理解 ADC 初始化、采样平均、阈值识别这几个部分。

## 本次实测结果

| 项目 | 值 |
| --- | --- |
| 开发板 | ESP32-S31-Korvo-1 |
| ESP-IDF | `v6.1-dev-5769-gfb14a3e7f45` |
| Target | `esp32s31` |
| 串口 | `/dev/ttyUSB0` |
| ADC 信号 | `BT_ARRAY_ADC` |
| GPIO | `GPIO42` |

本板实测到的按键电压大致如下：

| 按键 | raw 典型值 | voltage 典型值 |
| --- | ---: | ---: |
| 无按键 | `0` | `0 mV` |
| `SW6` | `309` | `249 mV` |
| `SW5` | `845` | `680 mV` |
| `SW4` | `1367` | `1101 mV` |
| `SW3` | `1813` | `1461 mV` |

这些值已经写进 demo 的阈值表。不同板子、电阻误差、手按时长可能让数值略有偏移，后面如果识别不准，优先看串口里打印的 `raw` 和 `voltage`，再调整阈值。
