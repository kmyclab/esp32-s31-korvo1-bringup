#include <stdlib.h>

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define BUTTON_ADC_GPIO 42
#define BUTTON_ADC_ATTEN ADC_ATTEN_DB_0
#define BUTTON_SAMPLE_COUNT 16
#define PRINT_PERIOD_MS 200
#define FORCE_PRINT_PERIOD_MS 2000
#define CHANGE_PRINT_MV 40

static const char *TAG = "adc_buttons";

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

static const char *button_name_from_voltage(int mv)
{
    for (size_t i = 0; i < sizeof(s_button_levels) / sizeof(s_button_levels[0]); i++) {
        if (mv >= s_button_levels[i].min_mv && mv < s_button_levels[i].max_mv) {
            return s_button_levels[i].name;
        }
    }

    return "NONE";
}

static bool adc_calibration_init(adc_unit_t unit, adc_channel_t channel, adc_atten_t atten,
                                 adc_cali_handle_t *out_handle)
{
    adc_cali_handle_t handle = NULL;
    esp_err_t ret = ESP_FAIL;
    bool calibrated = false;

#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    if (!calibrated) {
        adc_cali_curve_fitting_config_t cali_config = {
            .unit_id = unit,
            .chan = channel,
            .atten = atten,
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        ret = adc_cali_create_scheme_curve_fitting(&cali_config, &handle);
        if (ret == ESP_OK) {
            calibrated = true;
        }
    }
#endif

#if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    if (!calibrated) {
        adc_cali_line_fitting_config_t cali_config = {
            .unit_id = unit,
            .atten = atten,
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        ret = adc_cali_create_scheme_line_fitting(&cali_config, &handle);
        if (ret == ESP_OK) {
            calibrated = true;
        }
    }
#endif

    (void)ret;
    *out_handle = handle;
    if (calibrated) {
        ESP_LOGI(TAG, "ADC calibration enabled");
    } else {
        ESP_LOGW(TAG, "ADC calibration unavailable, voltage will be estimated from raw value");
    }

    return calibrated;
}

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

static int estimate_voltage_mv(int raw)
{
    return raw * 3300 / 4095;
}

void app_main(void)
{
    adc_unit_t unit = ADC_UNIT_1;
    adc_channel_t channel = ADC_CHANNEL_0;

    ESP_ERROR_CHECK(adc_oneshot_io_to_channel(BUTTON_ADC_GPIO, &unit, &channel));
    ESP_LOGI(TAG, "ESP32-S31-Korvo-1 ADC button scan");
    ESP_LOGI(TAG, "BT_ARRAY_ADC is connected to GPIO%d -> ADC unit %d channel %d",
             BUTTON_ADC_GPIO, unit + 1, channel);
    ESP_LOGI(TAG, "Using ADC_ATTEN_DB_0 because ESP32-S31 ADC currently exposes one attenuation level");
    ESP_LOGI(TAG, "Press SW3/SW4/SW5/SW6 one by one");

    adc_oneshot_unit_handle_t adc_handle = NULL;
    adc_oneshot_unit_init_cfg_t init_config = {
        .unit_id = unit,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config, &adc_handle));

    adc_oneshot_chan_cfg_t chan_config = {
        .atten = BUTTON_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_handle, channel, &chan_config));

    adc_cali_handle_t cali_handle = NULL;
    bool calibrated = adc_calibration_init(unit, channel, BUTTON_ADC_ATTEN, &cali_handle);

    int last_print_mv = -10000;
    TickType_t last_force_print = 0;

    while (1) {
        int raw = 0;
        int mv = 0;
        ESP_ERROR_CHECK(read_adc_average(adc_handle, channel, &raw));

        if (calibrated) {
            ESP_ERROR_CHECK(adc_cali_raw_to_voltage(cali_handle, raw, &mv));
        } else {
            mv = estimate_voltage_mv(raw);
        }

        TickType_t now = xTaskGetTickCount();
        bool changed = abs(mv - last_print_mv) >= CHANGE_PRINT_MV;
        bool force = (now - last_force_print) >= pdMS_TO_TICKS(FORCE_PRINT_PERIOD_MS);

        if (changed || force) {
            ESP_LOGI(TAG, "GPIO%d raw=%4d voltage=%4d mV button=%s",
                     BUTTON_ADC_GPIO, raw, mv, button_name_from_voltage(mv));
            last_print_mv = mv;
            last_force_print = now;
        }

        vTaskDelay(pdMS_TO_TICKS(PRINT_PERIOD_MS));
    }
}
