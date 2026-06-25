# Bring-up: Onboard RGB LED

This page is only about getting the demo running. After flashing, the onboard LED should cycle through red, green, blue, white, and off.

## Hardware

No external module is needed. The board has an onboard WS2812 RGB LED.

From the schematic:

```text
WS2812_CTRL -> GPIO37
```

## Verified Setup

```text
Board:      ESP32-S31-Korvo-1
Port:       /dev/ttyUSB0
ESP-IDF:    v6.1-dev-5769-gfb14a3e7f45
IDF_PATH:   $IDF_PATH
Target:     esp32s31
```

`esp32s31` is still a preview target in this ESP-IDF checkout, so keep `--preview` in the commands.

## Enter The Project

Working copy:

```bash
cd examples/02-ws2812-rgb-led
```

Archived copy in the notes:

```bash
cd examples/02-ws2812-rgb-led
```

## Load ESP-IDF

```bash
source /path/to/esp-idf/export.sh
idf.py --version
```

Expected version:

```text
ESP-IDF v6.1-dev-5769-gfb14a3e7f45
```

## Build

```bash
idf.py --preview set-target esp32s31
idf.py --preview build
```

The build creates:

```text
build/rgb_led.bin
```

Recorded size:

```text
rgb_led.bin binary size 0x2e850 bytes.
Smallest app partition is 0x100000 bytes.
0xd17b0 bytes (82%) free.
```

## Flash And Monitor

```bash
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

Exit monitor:

```text
Ctrl + ]
```

## Expected Result

The onboard RGB LED cycles through:

```text
red -> green -> blue -> white -> off
```

Expected logs:

```text
Project name:     rgb_led
rgb_led: ESP32-S31-Korvo-1 RGB LED test
rgb_led: Board WS2812 control pin: GPIO37
rgb_led: Set LED color: red (R=32, G=0, B=0)
rgb_led: Set LED color: green (R=0, G=32, B=0)
rgb_led: Set LED color: blue (R=0, G=0, B=32)
rgb_led: Set LED color: white (R=32, G=32, B=32)
rgb_led: Set LED color: off (R=0, G=0, B=0)
```

## Troubleshooting

Wrong serial port:

```bash
ls -l /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```

Missing preview flag:

```bash
idf.py --preview build
```

LED stays off:

- Check that you flashed `02-ws2812-rgb-led`, not `hello_world`.
- Check that monitor shows the color cycle logs.
- Check that the code uses `GPIO37`.

Flash size warning:

```text
Detected size(16384k) larger than the size in the binary image header(2048k).
```

This demo is fine with that warning. For larger demos with file systems or assets, change flash size to 16MB later.
