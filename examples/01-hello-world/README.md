# 01. Hello World

This is the first ESP-IDF sanity check for ESP32-S31-Korvo-1.

It verifies:

- ESP-IDF environment
- `esp32s31` preview target
- serial flashing
- serial monitor output

## Build And Flash

```bash
source /path/to/esp-idf/export.sh
idf.py --preview set-target esp32s31
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

Replace `/dev/ttyUSB0` with your serial port.

## Expected Output

The monitor should print the ESP-IDF hello world log and reboot countdown.

## Notes

If this example does not build or flash, fix the ESP-IDF environment before moving to board-specific peripherals.
