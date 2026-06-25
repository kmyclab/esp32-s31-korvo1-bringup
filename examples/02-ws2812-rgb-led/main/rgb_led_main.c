#include <stdint.h>

#include "driver/rmt_tx.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip_encoder.h"

#define WS2812_GPIO_NUM 37
#define WS2812_LED_COUNT 1
#define RMT_LED_STRIP_RESOLUTION_HZ 10000000
#define COLOR_HOLD_MS 1000

static const char *TAG = "rgb_led";
static uint8_t s_led_pixels[WS2812_LED_COUNT * 3];

typedef struct {
    const char *name;
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} rgb_color_t;

static void set_ws2812_pixel(uint8_t red, uint8_t green, uint8_t blue)
{
    // WS2812 expects color bytes in GRB order.
    s_led_pixels[0] = green;
    s_led_pixels[1] = red;
    s_led_pixels[2] = blue;
}

void app_main(void)
{
    ESP_LOGI(TAG, "ESP32-S31-Korvo-1 RGB LED test");
    ESP_LOGI(TAG, "Board WS2812 control pin: GPIO%d", WS2812_GPIO_NUM);

    rmt_channel_handle_t led_chan = NULL;
    rmt_tx_channel_config_t tx_chan_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .gpio_num = WS2812_GPIO_NUM,
        .mem_block_symbols = 64,
        .resolution_hz = RMT_LED_STRIP_RESOLUTION_HZ,
        .trans_queue_depth = 4,
    };
    ESP_ERROR_CHECK(rmt_new_tx_channel(&tx_chan_config, &led_chan));

    rmt_encoder_handle_t led_encoder = NULL;
    led_strip_encoder_config_t encoder_config = {
        .resolution = RMT_LED_STRIP_RESOLUTION_HZ,
    };
    ESP_ERROR_CHECK(rmt_new_led_strip_encoder(&encoder_config, &led_encoder));

    ESP_ERROR_CHECK(rmt_enable(led_chan));

    const rmt_transmit_config_t tx_config = {
        .loop_count = 0,
    };

    const rgb_color_t colors[] = {
        {"red", 32, 0, 0},
        {"green", 0, 32, 0},
        {"blue", 0, 0, 32},
        {"white", 32, 32, 32},
        {"off", 0, 0, 0},
    };

    while (1) {
        for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); i++) {
            const rgb_color_t *color = &colors[i];
            ESP_LOGI(TAG, "Set LED color: %s (R=%u, G=%u, B=%u)",
                     color->name, color->red, color->green, color->blue);
            set_ws2812_pixel(color->red, color->green, color->blue);
            ESP_ERROR_CHECK(rmt_transmit(led_chan, led_encoder, s_led_pixels,
                                         sizeof(s_led_pixels), &tx_config));
            ESP_ERROR_CHECK(rmt_tx_wait_all_done(led_chan, portMAX_DELAY));
            vTaskDelay(pdMS_TO_TICKS(COLOR_HOLD_MS));
        }
    }
}
