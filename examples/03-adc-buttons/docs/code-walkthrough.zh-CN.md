# 理解代码

代码入口在：

```text
adc_buttons/main/adc_buttons_main.c
```

这个 demo 做了三件事：

1. 把 `GPIO42` 映射成 ADC unit 和 channel。
2. 周期性读取 ADC，做简单平均，减少抖动。
3. 根据电压区间判断当前按下的是哪个按键。

## 1. 硬件模型

这块板子的 `SW3`、`SW4`、`SW5`、`SW6` 共享一根 ADC 线。它不是这种结构：

```text
SW3 -> GPIOA
SW4 -> GPIOB
SW5 -> GPIOC
SW6 -> GPIOD
```

而是这种结构：

```text
SW3 ----+
SW4 ----+
SW5 ----+--> 电阻分压 --> BT_ARRAY_ADC --> GPIO42 --> ADC
SW6 ----+
```

所以软件不能直接读四个 GPIO 电平，而是要读 ADC 电压。

## 2. 关键配置

```c
#define BUTTON_ADC_GPIO 42
#define BUTTON_ADC_ATTEN ADC_ATTEN_DB_0
#define BUTTON_SAMPLE_COUNT 16
#define PRINT_PERIOD_MS 200
#define FORCE_PRINT_PERIOD_MS 2000
#define CHANGE_PRINT_MV 40
```

| 宏 | 作用 |
| --- | --- |
| `BUTTON_ADC_GPIO` | ADC 按键阵列接到 `GPIO42` |
| `BUTTON_ADC_ATTEN` | ADC 衰减档位，当前必须使用 `ADC_ATTEN_DB_0` |
| `BUTTON_SAMPLE_COUNT` | 每次读取时采样 16 次再平均 |
| `PRINT_PERIOD_MS` | 主循环每 200 ms 检查一次 |
| `FORCE_PRINT_PERIOD_MS` | 即使数值没变化，也每 2 秒打印一次 |
| `CHANGE_PRINT_MV` | 电压变化超过 40 mV 才立即打印 |

这里最容易踩坑的是 `BUTTON_ADC_ATTEN`。

当前 ESP-IDF 对 `esp32s31` 的 ADC 能力描述里只开放了一个 attenuation level。实测如果用 `ADC_ATTEN_DB_12`，启动后会在 `adc_oneshot_config_channel()` 报 `invalid attenuation` 并重启。因此 demo 使用 `ADC_ATTEN_DB_0`。

## 3. 阈值表

```c
typedef struct {
    const char *name;
    int min_mv;
    int max_mv;
} button_level_t;

static const button_level_t s_button_levels[] = {
    {"SW6", 100, 465},
    {"SW5", 465, 890},
    {"SW4", 890, 1280},
    {"SW3", 1280, 2200},
};
```

这个表把电压范围映射成按键名称。

本次实测典型电压：

```text
NONE:   0 mV
SW6 : 249 mV
SW5 : 680 mV
SW4 : 1101 mV
SW3 : 1461 mV
```

阈值取相邻电压的大致中点：

```text
SW6 和 SW5 中间: (249 + 680) / 2  ~= 465
SW5 和 SW4 中间: (680 + 1101) / 2 ~= 890
SW4 和 SW3 中间: (1101 + 1461) / 2 ~= 1280
```

这样电压落在 `100~465 mV` 认为是 `SW6`，落在 `465~890 mV` 认为是 `SW5`，以此类推。

## 4. 电压到按键名称

```c
static const char *button_name_from_voltage(int mv)
{
    for (size_t i = 0; i < sizeof(s_button_levels) / sizeof(s_button_levels[0]); i++) {
        if (mv >= s_button_levels[i].min_mv && mv < s_button_levels[i].max_mv) {
            return s_button_levels[i].name;
        }
    }

    return "NONE";
}
```

逻辑很直接：

```text
输入 mv
  |
  v
遍历 s_button_levels
  |
  +-- 落在某个 [min_mv, max_mv) 区间 -> 返回 SWx
  |
  +-- 所有区间都不匹配 -> 返回 NONE
```

这里没有做复杂状态机，也没有做消抖。这个 demo 的目标是验证硬件和 ADC 通路；后面如果要做产品级按键，可以在此基础上加“按下确认”“长按”“重复触发”等逻辑。

## 5. ADC 初始化流程

`app_main()` 前半段完成 ADC 初始化：

```c
adc_unit_t unit = ADC_UNIT_1;
adc_channel_t channel = ADC_CHANNEL_0;

ESP_ERROR_CHECK(adc_oneshot_io_to_channel(BUTTON_ADC_GPIO, &unit, &channel));
```

这里没有手写 `GPIO42` 对应哪个 ADC channel，而是让 IDF 帮我们查：

```text
GPIO42 -> ADC unit 1 channel 0
```

然后创建 ADC oneshot unit：

```c
adc_oneshot_unit_init_cfg_t init_config = {
    .unit_id = unit,
};
ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config, &adc_handle));
```

再配置 channel：

```c
adc_oneshot_chan_cfg_t chan_config = {
    .atten = BUTTON_ADC_ATTEN,
    .bitwidth = ADC_BITWIDTH_DEFAULT,
};
ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_handle, channel, &chan_config));
```

初始化流程可以简化成：

```text
app_main
  |
  v
adc_oneshot_io_to_channel(GPIO42)
  |
  v
adc_oneshot_new_unit()
  |
  v
adc_oneshot_config_channel()
  |
  v
进入循环读取 ADC
```

## 6. ADC 校准

代码里有一个 `adc_calibration_init()`，它会尝试启用 IDF 提供的 ADC 校准方案。

```text
curve fitting calibration
  |
  +-- 可用 -> 使用校准
  |
  +-- 不可用 -> 尝试 line fitting
                    |
                    +-- 可用 -> 使用校准
                    |
                    +-- 不可用 -> raw 按比例估算电压
```

当前这块板和这版 IDF 下，串口会打印：

```text
ADC calibration unavailable, voltage will be estimated from raw value
```

所以会走估算：

```c
static int estimate_voltage_mv(int raw)
{
    return raw * 3300 / 4095;
}
```

这个电压不是高精度测量值，只用于区分几个按键档位。对于按键阵列测试已经够用。

## 7. 采样平均

```c
static int read_adc_average(adc_oneshot_unit_handle_t adc_handle, adc_channel_t channel, int *raw_out)
{
    int raw_sum = 0;

    for (int i = 0; i < BUTTON_SAMPLE_COUNT; i++) {
        int raw = 0;
        ESP_ERROR_CHECK(adc_oneshot_read(adc_handle, channel, &raw));
        raw_sum += raw;
    }

    *raw_out = raw_sum / BUTTON_SAMPLE_COUNT;
    return ESP_OK;
}
```

每轮不是只读一次，而是连续读 16 次求平均。这样能压掉一部分 ADC 抖动，让串口输出更稳定。

流程：

```text
raw_sum = 0
重复 16 次:
  adc_oneshot_read()
  raw_sum += raw
raw = raw_sum / 16
```

## 8. 主循环

主循环每 200 ms 跑一次：

```c
while (1) {
    read_adc_average(..., &raw);

    if (calibrated) {
        adc_cali_raw_to_voltage(cali_handle, raw, &mv);
    } else {
        mv = estimate_voltage_mv(raw);
    }

    if (changed || force) {
        ESP_LOGI(TAG, "GPIO%d raw=%4d voltage=%4d mV button=%s",
                 BUTTON_ADC_GPIO, raw, mv, button_name_from_voltage(mv));
    }

    vTaskDelay(pdMS_TO_TICKS(PRINT_PERIOD_MS));
}
```

完整流程：

```text
while (1)
  |
  v
读取 16 次 ADC 并平均
  |
  v
raw 转成 mV
  |
  v
判断是否需要打印
  |
  +-- 电压变化 >= 40 mV -> 打印
  |
  +-- 距离上次打印 >= 2 秒 -> 打印
  |
  +-- 否则不打印
  |
  v
延时 200 ms
```

输出包含四个字段：

```text
GPIO42 raw=1367 voltage=1101 mV button=SW4
```

| 字段 | 含义 |
| --- | --- |
| `GPIO42` | 当前读取的 ADC 输入脚 |
| `raw` | ADC 原始值 |
| `voltage` | 估算电压 |
| `button` | 根据阈值识别出的按键 |

## 9. 想继续改什么

### 改阈值

如果你的板子数值略有差异，改这里：

```c
static const button_level_t s_button_levels[] = {
    {"SW6", 100, 465},
    {"SW5", 465, 890},
    {"SW4", 890, 1280},
    {"SW3", 1280, 2200},
};
```

### 改采样稳定性

如果串口输出跳动比较明显，可以把采样次数加大：

```c
#define BUTTON_SAMPLE_COUNT 32
```

代价是响应会稍慢一点。

### 加简单按键事件

现在程序只是打印当前识别结果。如果要改成“按下触发一次”，可以保存上一次识别出的按键：

```text
last_button
current_button

current_button != last_button
  |
  +-- NONE -> SWx: 触发按下事件
  |
  +-- SWx -> NONE: 触发松开事件
```

这一步适合后面做菜单、音量、模式切换时再加。
