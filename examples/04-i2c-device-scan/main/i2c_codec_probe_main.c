#include <stdio.h>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define I2C_SDA_GPIO GPIO_NUM_0
#define I2C_SCL_GPIO GPIO_NUM_1
#define I2C_FREQ_HZ 100000
#define I2C_PROBE_TIMEOUT_MS 50
#define ES8389_SCHEMATIC_8BIT_ADDR 0x20
#define ES8389_EXPECTED_7BIT_ADDR (ES8389_SCHEMATIC_8BIT_ADDR >> 1)

static const char *TAG = "i2c_codec_probe";

static const char *known_device_name(uint8_t addr)
{
    switch (addr) {
    case ES8389_EXPECTED_7BIT_ADDR:
        return "ES8389 codec, schematic 8-bit address 0x20";
    case 0x14:
        return "board I2C device, schematic also marks 0x14";
    case 0x0a:
        return "possible LCD touch/controller 0x14 8-bit address";
    case 0x3c:
    case 0x3d:
        return "possible OLED/display controller";
    default:
        return NULL;
    }
}

static void print_scan_table(i2c_master_bus_handle_t bus_handle, int *found_count)
{
    printf("     0  1  2  3  4  5  6  7  8  9  a  b  c  d  e  f\r\n");

    for (uint8_t base = 0; base < 0x80; base += 0x10) {
        printf("%02x: ", base);
        for (uint8_t offset = 0; offset < 0x10; offset++) {
            uint8_t addr = base + offset;

            if (addr < 0x08 || addr > 0x77) {
                printf("   ");
                continue;
            }

            esp_err_t ret = i2c_master_probe(bus_handle, addr, I2C_PROBE_TIMEOUT_MS);
            if (ret == ESP_OK) {
                printf("%02x ", addr);
                (*found_count)++;
            } else if (ret == ESP_ERR_TIMEOUT) {
                printf("UU ");
            } else {
                printf("-- ");
            }
        }
        printf("\r\n");
    }
}

static void print_found_devices(i2c_master_bus_handle_t bus_handle)
{
    int found_count = 0;

    ESP_LOGI(TAG, "I2C scan table, 7-bit addresses");
    print_scan_table(bus_handle, &found_count);

    ESP_LOGI(TAG, "Found %d I2C device(s)", found_count);

    for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
        esp_err_t ret = i2c_master_probe(bus_handle, addr, I2C_PROBE_TIMEOUT_MS);
        if (ret == ESP_OK) {
            const char *name = known_device_name(addr);
            if (name) {
                ESP_LOGI(TAG, "0x%02x: ACK (%s)", addr, name);
            } else {
                ESP_LOGI(TAG, "0x%02x: ACK", addr);
            }
        }
    }

    esp_err_t codec_ret = i2c_master_probe(bus_handle, ES8389_EXPECTED_7BIT_ADDR, I2C_PROBE_TIMEOUT_MS);
    if (codec_ret == ESP_OK) {
        ESP_LOGI(TAG, "Codec probe OK: ES8389 answered at 7-bit address 0x%02x",
                 ES8389_EXPECTED_7BIT_ADDR);
    } else {
        ESP_LOGW(TAG, "Codec probe failed at 7-bit address 0x%02x: %s",
                 ES8389_EXPECTED_7BIT_ADDR,
                 esp_err_to_name(codec_ret));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "ESP32-S31-Korvo-1 I2C codec probe");
    ESP_LOGI(TAG, "Schematic: ES8389 CDATA/CCLK -> GPIO0/GPIO1");
    ESP_LOGI(TAG, "Schematic marks ES8389 address 0x%02x as 8-bit address, scan expects 7-bit 0x%02x",
             ES8389_SCHEMATIC_8BIT_ADDR, ES8389_EXPECTED_7BIT_ADDR);
    ESP_LOGI(TAG, "I2C SDA GPIO%d, SCL GPIO%d, frequency %d Hz",
             I2C_SDA_GPIO, I2C_SCL_GPIO, I2C_FREQ_HZ);

    i2c_master_bus_config_t bus_config = {
        .i2c_port = -1,
        .sda_io_num = I2C_SDA_GPIO,
        .scl_io_num = I2C_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    i2c_master_bus_handle_t bus_handle = NULL;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus_handle));

    while (1) {
        print_found_devices(bus_handle);
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
