# 代码走读：板载 RGB LED

先跑通 [bringup.md](bringup.md)，再看这篇。这里不讲命令，只讲这份代码怎么工作、哪里可以改。

## 文件

```text
rgb_led/
├── CMakeLists.txt
├── main/
│   ├── CMakeLists.txt
│   ├── rgb_led_main.c
│   ├── led_strip_encoder.c
│   └── led_strip_encoder.h
└── sdkconfig
```

主逻辑在 `main/rgb_led_main.c`。

`led_strip_encoder.c/.h` 是从 ESP-IDF 的 RMT LED strip 示例里拿来的编码器。它负责把普通字节转成 WS2812 需要的高低电平时序。平时主要看 `rgb_led_main.c` 就够。

## 数据怎么走

```text
colors[] 颜色表
    |
    v
set_ws2812_pixel()
    |
    v
s_led_pixels[]          按 WS2812 的 GRB 顺序摆放
    |
    v
rmt_transmit()
    |
    v
led_strip_encoder       把字节编码成 WS2812 高低电平时序
    |
    v
RMT TX
    |
    v
GPIO37 / WS2812_CTRL
    |
    v
板载 WS2812 RGB LED
```

## 程序流程

```text
app_main()
    |
    +-- 创建 RMT TX 通道
    |
    +-- 创建 WS2812 encoder
    |
    +-- 使能 RMT TX
    |
    `-- while (1)
            |
            +-- 从 colors[] 取一个颜色
            |
            +-- set_ws2812_pixel() 写入 s_led_pixels[]
            |
            +-- rmt_transmit() 发送
            |
            +-- rmt_tx_wait_all_done() 等待发送完成
            |
            `-- vTaskDelay() 延时 1 秒，然后继续下一个颜色
```

## 关键配置

```c
#define WS2812_GPIO_NUM 37
#define WS2812_LED_COUNT 1
#define RMT_LED_STRIP_RESOLUTION_HZ 10000000
#define COLOR_HOLD_MS 1000
```

含义：

- `WS2812_GPIO_NUM`：板载 RGB LED 控制脚，来自原理图。
- `WS2812_LED_COUNT`：板上只测一颗灯。
- `RMT_LED_STRIP_RESOLUTION_HZ`：RMT 计时分辨率。10 MHz 表示 1 tick = 0.1 us。
- `COLOR_HOLD_MS`：每个颜色停留时间。

RMT 通道配置：

```c
rmt_tx_channel_config_t tx_chan_config = {
    .clk_src = RMT_CLK_SRC_DEFAULT,
    .gpio_num = WS2812_GPIO_NUM,
    .mem_block_symbols = 64,
    .resolution_hz = RMT_LED_STRIP_RESOLUTION_HZ,
    .trans_queue_depth = 4,
};
```

这里最重要的是 `.gpio_num` 和 `.resolution_hz`。前者决定从哪个脚输出，后者决定波形计时精度。

## 颜色表

```c
const rgb_color_t colors[] = {
    {"red", 32, 0, 0},
    {"green", 0, 32, 0},
    {"blue", 0, 0, 32},
    {"white", 32, 32, 32},
    {"off", 0, 0, 0},
};
```

这里用 `32` 而不是 `255`，是为了降低亮度。板载 RGB LED 离眼睛很近，满亮会比较刺眼。

要改颜色顺序，直接改这个数组。

## 为什么是 GRB

很多 WS2812 不是按 RGB 收数据，而是 GRB。

```c
static void set_ws2812_pixel(uint8_t red, uint8_t green, uint8_t blue)
{
    s_led_pixels[0] = green;
    s_led_pixels[1] = red;
    s_led_pixels[2] = blue;
}
```

这块板实测这个顺序是对的。如果后面换 LED，出现红绿蓝错位，优先改这里。

## 发送一帧

```c
ESP_ERROR_CHECK(rmt_transmit(led_chan, led_encoder, s_led_pixels,
                             sizeof(s_led_pixels), &tx_config));
ESP_ERROR_CHECK(rmt_tx_wait_all_done(led_chan, portMAX_DELAY));
```

第一行把当前颜色数据交给 RMT。第二行等这次发送完成。发送完成后，WS2812 会保持最后收到的颜色，不需要一直刷新。

## 常见改法

更快闪烁：

```c
#define COLOR_HOLD_MS 200
```

调亮：

```c
{"red", 80, 0, 0}
```

只显示红色和关闭：

```c
const rgb_color_t colors[] = {
    {"red", 32, 0, 0},
    {"off", 0, 0, 0},
};
```

换引脚测试外接 WS2812：

```c
#define WS2812_GPIO_NUM 10
```

注意外接灯带要共地，供电能力也要够。
