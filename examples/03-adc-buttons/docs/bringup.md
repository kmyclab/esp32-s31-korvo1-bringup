# Run It First

## 1. Hardware

Connect the board to the computer over USB.

The serial port used during verification was:

```bash
/dev/ttyUSB0
```

Buttons under test:

```text
SW3 / SW4 / SW5 / SW6
```

Schematic-level signal path:

```text
SW3/SW4/SW5/SW6
        |
        v
Resistor ladder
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

## 2. Enter the Project

Build from the archived project under the note directory:

```bash
cd examples/03-adc-buttons
```

Load the ESP-IDF environment:

```bash
source /path/to/esp-idf/export.sh
```

## 3. Build

`esp32s31` is a preview target in this ESP-IDF version, so keep `--preview` in the commands.

Set the target before the first build:

```bash
idf.py --preview set-target esp32s31
```

Build:

```bash
idf.py --preview build
```

A successful build prints something similar to:

```text
Generated .../build/adc_buttons.bin
adc_buttons.bin binary size ... Smallest app partition is 0x100000 bytes. ... free.
```

## 4. Flash and Monitor

```bash
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

If your board is not on `/dev/ttyUSB0`, check the available ports:

```bash
ls /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```

Exit monitor:

```text
Ctrl + ]
```

## 5. Expected Output

At boot, the program prints:

```text
adc_buttons: ESP32-S31-Korvo-1 ADC button scan
adc_buttons: BT_ARRAY_ADC is connected to GPIO42 -> ADC unit 1 channel 0
adc_buttons: Using ADC_ATTEN_DB_0 because ESP32-S31 ADC currently exposes one attenuation level
adc_buttons: Press SW3/SW4/SW5/SW6 one by one
```

With no button pressed:

```text
adc_buttons: GPIO42 raw=   0 voltage=   0 mV button=NONE
```

Press each button. The output should look like:

```text
adc_buttons: GPIO42 raw=1813 voltage=1461 mV button=SW3
adc_buttons: GPIO42 raw=1367 voltage=1101 mV button=SW4
adc_buttons: GPIO42 raw= 845 voltage= 680 mV button=SW5
adc_buttons: GPIO42 raw= 309 voltage= 249 mV button=SW6
adc_buttons: GPIO42 raw=   0 voltage=   0 mV button=NONE
```

After releasing the button, the result returns to `button=NONE`.

## 6. Known Notes

### `ADC calibration unavailable`

You may see:

```text
ADC calibration unavailable, voltage will be estimated from raw value
```

This is not a failure. ADC calibration is not available for this target in the current setup, so the demo estimates voltage from the raw ADC value. Button detection depends on separate resistor-ladder levels, not precision voltage measurement.

### Do not use `ADC_ATTEN_DB_12`

If the code uses:

```c
#define BUTTON_ADC_ATTEN ADC_ATTEN_DB_12
```

the program fails at runtime with:

```text
adc_oneshot_config_channel(...): invalid attenuation
```

The reason is that the current ESP-IDF SoC capability for `esp32s31` sets `SOC_ADC_ATTEN_NUM` to `1U`, so the driver only accepts `ADC_ATTEN_DB_0`. This demo already uses `ADC_ATTEN_DB_0`.

### Button Detection Is Not Stable

First check the printed `voltage`:

```text
GPIO42 raw=1367 voltage=1101 mV button=SW4
```

If a button falls close to the neighboring range, adjust the threshold table in `main/adc_buttons_main.c`:

```c
static const button_level_t s_button_levels[] = {
    {"SW6", 100, 465},
    {"SW5", 465, 890},
    {"SW4", 890, 1280},
    {"SW3", 1280, 2200},
};
```

A good threshold is usually the midpoint between two typical button voltages.
