# 04. I2C Device Scan

This example scans the ESP32-S31-Korvo-1 I2C bus used by the ES8389 codec.

## Hardware

```text
GPIO0 -> I2C SDA
GPIO1 -> I2C SCL
```

Expected ES8389 address:

```text
7-bit address:   0x10
8-bit write addr: 0x20
```

## Build And Flash

```bash
source /path/to/esp-idf/export.sh
idf.py --preview set-target esp32s31
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

## Expected Result

The monitor prints an I2C scan table every 5 seconds. ES8389 should ACK at 7-bit address `0x10`.

You may also see another board device around `0x14`; check the schematic before assigning meaning to non-codec addresses.

## Why This Matters

Before debugging I2S or codec audio, confirm that ES8389 is visible on I2C. If the codec does not ACK, audio playback cannot be initialized reliably.
