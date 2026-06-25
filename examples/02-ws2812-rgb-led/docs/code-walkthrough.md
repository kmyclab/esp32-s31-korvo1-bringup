# Code Walkthrough: Onboard RGB LED

Run [bringup.md](bringup.md) first. This page explains how the code works and what is worth changing.

## Files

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

The main logic is in `main/rgb_led_main.c`.

`led_strip_encoder.c/.h` comes from the ESP-IDF RMT LED strip example. It converts bytes into the high/low timing required by WS2812. Most of the time, you only need to read `rgb_led_main.c`.

## Data Path

```text
colors[] table
    |
    v
set_ws2812_pixel()
    |
    v
s_led_pixels[]          bytes in WS2812 GRB order
    |
    v
rmt_transmit()
    |
    v
led_strip_encoder       encodes bytes into WS2812 timing
    |
    v
RMT TX
    |
    v
GPIO37 / WS2812_CTRL
    |
    v
onboard WS2812 RGB LED
```

## Runtime Flow

```text
app_main()
    |
    +-- Create RMT TX channel
    |
    +-- Create WS2812 encoder
    |
    +-- Enable RMT TX
    |
    `-- while (1)
            |
            +-- Pick one color from colors[]
            |
            +-- set_ws2812_pixel() writes s_led_pixels[]
            |
            +-- rmt_transmit() sends the frame
            |
            +-- rmt_tx_wait_all_done() waits for completion
            |
            `-- vTaskDelay() waits 1 second, then moves to next color
```

## Key Configuration

```c
#define WS2812_GPIO_NUM 37
#define WS2812_LED_COUNT 1
#define RMT_LED_STRIP_RESOLUTION_HZ 10000000
#define COLOR_HOLD_MS 1000
```

Meaning:

- `WS2812_GPIO_NUM`: onboard RGB LED control pin from the schematic.
- `WS2812_LED_COUNT`: this demo controls one LED.
- `RMT_LED_STRIP_RESOLUTION_HZ`: RMT timing resolution. 10 MHz means 1 tick = 0.1 us.
- `COLOR_HOLD_MS`: how long each color stays on.

RMT channel setup:

```c
rmt_tx_channel_config_t tx_chan_config = {
    .clk_src = RMT_CLK_SRC_DEFAULT,
    .gpio_num = WS2812_GPIO_NUM,
    .mem_block_symbols = 64,
    .resolution_hz = RMT_LED_STRIP_RESOLUTION_HZ,
    .trans_queue_depth = 4,
};
```

The important fields are `.gpio_num` and `.resolution_hz`. One selects the output pin, the other controls timing precision.

## Color Table

```c
const rgb_color_t colors[] = {
    {"red", 32, 0, 0},
    {"green", 0, 32, 0},
    {"blue", 0, 0, 32},
    {"white", 32, 32, 32},
    {"off", 0, 0, 0},
};
```

The demo uses `32` instead of `255` to keep brightness low. Full brightness is uncomfortable at close range.

Change this array to change color order.

## Why GRB

Many WS2812 LEDs receive data in GRB order, not RGB.

```c
static void set_ws2812_pixel(uint8_t red, uint8_t green, uint8_t blue)
{
    s_led_pixels[0] = green;
    s_led_pixels[1] = red;
    s_led_pixels[2] = blue;
}
```

This order was verified on this board. If red, green, and blue are swapped on another LED, fix it here first.

## Sending One Frame

```c
ESP_ERROR_CHECK(rmt_transmit(led_chan, led_encoder, s_led_pixels,
                             sizeof(s_led_pixels), &tx_config));
ESP_ERROR_CHECK(rmt_tx_wait_all_done(led_chan, portMAX_DELAY));
```

The first line starts the RMT transfer. The second line waits for completion. After that, WS2812 keeps the last received color, so no continuous refresh is needed.

## Useful Edits

Blink faster:

```c
#define COLOR_HOLD_MS 200
```

Increase brightness:

```c
{"red", 80, 0, 0}
```

Only blink red:

```c
const rgb_color_t colors[] = {
    {"red", 32, 0, 0},
    {"off", 0, 0, 0},
};
```

Drive an external WS2812 on another pin:

```c
#define WS2812_GPIO_NUM 10
```

For external LEDs, make sure the LED power supply and the board share ground.
