# Code Walkthrough

The entry point is:

```text
adc_buttons/main/adc_buttons_main.c
```

This demo does three things:

1. Maps `GPIO42` to an ADC unit and channel.
2. Reads the ADC periodically and averages several samples to reduce jitter.
3. Converts the voltage range into a button name.

## 1. Hardware Model

On this board, `SW3`, `SW4`, `SW5`, and `SW6` share one ADC input. The wiring is not:

```text
SW3 -> GPIOA
SW4 -> GPIOB
SW5 -> GPIOC
SW6 -> GPIOD
```

It is closer to:

```text
SW3 ----+
SW4 ----+
SW5 ----+--> Resistor ladder --> BT_ARRAY_ADC --> GPIO42 --> ADC
SW6 ----+
```

So the firmware cannot read four GPIO levels directly. It has to read one ADC voltage.

## 2. Key Configuration

```c
#define BUTTON_ADC_GPIO 42
#define BUTTON_ADC_ATTEN ADC_ATTEN_DB_0
#define BUTTON_SAMPLE_COUNT 16
#define PRINT_PERIOD_MS 200
#define FORCE_PRINT_PERIOD_MS 2000
#define CHANGE_PRINT_MV 40
```

| Macro | Purpose |
| --- | --- |
| `BUTTON_ADC_GPIO` | ADC button array input, connected to `GPIO42` |
| `BUTTON_ADC_ATTEN` | ADC attenuation. Use `ADC_ATTEN_DB_0` for the current driver |
| `BUTTON_SAMPLE_COUNT` | Take 16 samples and average them |
| `PRINT_PERIOD_MS` | Check the ADC every 200 ms |
| `FORCE_PRINT_PERIOD_MS` | Print at least once every 2 seconds |
| `CHANGE_PRINT_MV` | Print immediately if voltage changes by at least 40 mV |

The easy trap is `BUTTON_ADC_ATTEN`.

In the current ESP-IDF target support for `esp32s31`, only one ADC attenuation level is exposed. If the code uses `ADC_ATTEN_DB_12`, `adc_oneshot_config_channel()` fails with `invalid attenuation` and the board reboots. This demo uses `ADC_ATTEN_DB_0`.

## 3. Threshold Table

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

This table maps a voltage range to a button name.

Typical values measured on this board:

```text
NONE:   0 mV
SW6 : 249 mV
SW5 : 680 mV
SW4 : 1101 mV
SW3 : 1461 mV
```

Thresholds are placed near the midpoints between neighboring button voltages:

```text
Between SW6 and SW5: (249 + 680) / 2  ~= 465
Between SW5 and SW4: (680 + 1101) / 2 ~= 890
Between SW4 and SW3: (1101 + 1461) / 2 ~= 1280
```

So `100~465 mV` is treated as `SW6`, `465~890 mV` as `SW5`, and so on.

## 4. Voltage to Button Name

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

The logic is simple:

```text
Input mv
  |
  v
Loop over s_button_levels
  |
  +-- In a [min_mv, max_mv) range -> return SWx
  |
  +-- No range matched -> return NONE
```

There is no full key state machine or debounce logic here. This demo is meant to verify the hardware and ADC path. Product-level button handling can be added later, such as press confirmation, long press, and repeat events.

## 5. ADC Initialization Flow

The first half of `app_main()` initializes the ADC:

```c
adc_unit_t unit = ADC_UNIT_1;
adc_channel_t channel = ADC_CHANNEL_0;

ESP_ERROR_CHECK(adc_oneshot_io_to_channel(BUTTON_ADC_GPIO, &unit, &channel));
```

The code does not hard-code the ADC channel for `GPIO42`. It asks ESP-IDF to resolve it:

```text
GPIO42 -> ADC unit 1 channel 0
```

Then it creates the ADC oneshot unit:

```c
adc_oneshot_unit_init_cfg_t init_config = {
    .unit_id = unit,
};
ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config, &adc_handle));
```

Then it configures the channel:

```c
adc_oneshot_chan_cfg_t chan_config = {
    .atten = BUTTON_ADC_ATTEN,
    .bitwidth = ADC_BITWIDTH_DEFAULT,
};
ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_handle, channel, &chan_config));
```

The setup flow:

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
Enter ADC read loop
```

## 6. ADC Calibration

The code has an `adc_calibration_init()` helper. It tries to enable the ADC calibration schemes provided by ESP-IDF.

```text
curve fitting calibration
  |
  +-- Available -> use calibration
  |
  +-- Not available -> try line fitting
                        |
                        +-- Available -> use calibration
                        |
                        +-- Not available -> estimate voltage from raw value
```

With this board and this ESP-IDF version, the serial output is:

```text
ADC calibration unavailable, voltage will be estimated from raw value
```

So the code uses:

```c
static int estimate_voltage_mv(int raw)
{
    return raw * 3300 / 4095;
}
```

This is not a precision voltage measurement. It is only used to separate the button levels, which is enough for this test.

## 7. Averaged Sampling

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

Each loop reads 16 ADC samples and averages them. This reduces some ADC jitter and makes the monitor output easier to read.

Flow:

```text
raw_sum = 0
Repeat 16 times:
  adc_oneshot_read()
  raw_sum += raw
raw = raw_sum / 16
```

## 8. Main Loop

The main loop runs every 200 ms:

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

Full flow:

```text
while (1)
  |
  v
Read 16 ADC samples and average them
  |
  v
Convert raw to mV
  |
  v
Decide whether to print
  |
  +-- Voltage changed by >= 40 mV -> print
  |
  +-- Last print was >= 2 seconds ago -> print
  |
  +-- Otherwise do not print
  |
  v
Delay 200 ms
```

The output has four fields:

```text
GPIO42 raw=1367 voltage=1101 mV button=SW4
```

| Field | Meaning |
| --- | --- |
| `GPIO42` | ADC input pin being read |
| `raw` | Raw ADC value |
| `voltage` | Estimated voltage |
| `button` | Button name derived from the threshold table |

## 9. Useful Changes

### Adjust Thresholds

If your board reads slightly different values, adjust this table:

```c
static const button_level_t s_button_levels[] = {
    {"SW6", 100, 465},
    {"SW5", 465, 890},
    {"SW4", 890, 1280},
    {"SW3", 1280, 2200},
};
```

### Make Sampling More Stable

If the output jumps too much, increase the sample count:

```c
#define BUTTON_SAMPLE_COUNT 32
```

The tradeoff is slightly slower response.

### Add Simple Button Events

The current program only prints the detected state. To trigger once on press, keep the previous button state:

```text
last_button
current_button

current_button != last_button
  |
  +-- NONE -> SWx: press event
  |
  +-- SWx -> NONE: release event
```

This is a good next step when the buttons are used for menus, volume control, or mode switching.
