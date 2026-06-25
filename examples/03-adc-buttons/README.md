# 03 ADC Button Array Test

This note tests the four function buttons on the ESP32-S31-Korvo-1 board: `SW3`, `SW4`, `SW5`, and `SW6`.

These buttons are not wired to four independent GPIOs. They share one ADC input through a resistor ladder. Pressing each button produces a different ADC voltage, and the firmware maps the voltage range back to a button name.

## Files

```text
03-adc-buttons/
+-- adc_buttons/                 # Standalone ESP-IDF project
+-- tutorials/
    +-- en/
        +-- README.md            # This page
        +-- bringup.md           # Run it first
        +-- code_walkthrough.md  # Understand the code
```

## Reading Order

1. Start with [bringup.md](bringup.md) to build, flash, and verify button detection.
2. Then read [code_walkthrough.md](code_walkthrough.md) to understand ADC setup, averaged sampling, and threshold-based button detection.

## Verified Result

| Item | Value |
| --- | --- |
| Board | ESP32-S31-Korvo-1 |
| ESP-IDF | `v6.1-dev-5769-gfb14a3e7f45` |
| Target | `esp32s31` |
| Serial port | `/dev/ttyUSB0` |
| ADC signal | `BT_ARRAY_ADC` |
| GPIO | `GPIO42` |

Measured button voltages on this board:

| Button | Typical raw value | Typical voltage |
| --- | ---: | ---: |
| No button | `0` | `0 mV` |
| `SW6` | `309` | `249 mV` |
| `SW5` | `845` | `680 mV` |
| `SW4` | `1367` | `1101 mV` |
| `SW3` | `1813` | `1461 mV` |

These values are already used by the demo threshold table. Different boards, resistor tolerance, and press timing can shift the readings slightly. If detection is not stable, first check the printed `raw` and `voltage` values, then adjust the thresholds.
