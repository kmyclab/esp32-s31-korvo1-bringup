# ESP32-S31-Korvo-1 Bring-Up

Practical ESP-IDF examples and hardware notes for the ESP32-S31-Korvo-1 board.

This project is intended to be a reproducible bring-up cookbook: each example is a small ESP-IDF project with its own English and Chinese notes. The focus is real hardware behavior, board-specific pitfalls, and code that can be copied into new projects.

[中文说明](README.zh-CN.md)

![ESP32-S31-Korvo-1 board](assets/photos/esp32-s31-korvo1-board-top.jpg)

## Highlights

- Working ES8389 + NS4150 speaker playback.
- Working Bluetooth A2DP Sink with phone music playback.
- ESP-GMF board manager verification for the official audio path.
- Manual I2S playback example documenting the ES8389 no-sound pitfall.
- WS2812 RGB LED, ADC buttons, and I2C device scan examples.
- English and Chinese documentation kept next to each example.

## Tested Hardware

```text
Board:  ESP32-S31-Korvo-1 V1.1
Module: ESP32-S31-WROOM-3
Codec:  ES8389
PA:     NS4150
Target: esp32s31
```

The board is a multimedia development board for smart audio and HMI applications. It includes dual microphones, speaker output, microSD, a 4.3-inch LCD subboard interface, and a DVP camera interface.

`esp32s31` is a preview target in the currently used ESP-IDF, so most commands use `--preview`.

## Board Resources

![ESP32-S31-Korvo-1 board resources](assets/diagrams/esp32-s31-korvo1-board-resources.png)

More photos:

- [Package photo](assets/photos/esp32-s31-korvo1-box.jpg)
- [Factory demo running on LCD](assets/photos/esp32-s31-korvo1-factory-demo.jpg)
- [Top-side board photo](assets/photos/esp32-s31-korvo1-board-top.jpg)

## Quick Start

```bash
source /path/to/esp-idf/export.sh
cd examples/05-es8389-i2s-playback
idf.py --preview set-target esp32s31
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

Replace `/dev/ttyUSB0` with your serial port.

## Example Status

| No. | Example | Status | Notes |
| --- | --- | --- | --- |
| 01 | [Hello World](examples/01-hello-world) | Working | Basic ESP-IDF build, flash, monitor flow |
| 02 | [WS2812 RGB LED](examples/02-ws2812-rgb-led) | Working | WS2812 on GPIO37 |
| 03 | [ADC Buttons](examples/03-adc-buttons) | Working | ADC button input on GPIO42 |
| 04 | [I2C Device Scan](examples/04-i2c-device-scan) | Working | ES8389 found at 7-bit address 0x10 |
| 05 | [ES8389 I2S Playback](examples/05-es8389-i2s-playback) | Working | Manual STD I2S playback, MCLK disabled |
| 06 | [GMF ES8389 Playback](examples/06-gmf-es8389-playback) | Working | Official GMF board manager audio path |
| 07 | [GMF A2DP Sink](examples/07-gmf-a2dp-sink) | Working | Phone music playback over Classic Bluetooth A2DP |

## Documentation

- [Board overview](docs/board-overview.md)
- [Pinout](docs/pinout.md)
- [Audio system](docs/audio-system.md)
- [Audio troubleshooting](docs/troubleshooting-audio.md)
- [Roadmap](docs/roadmap.md)

Chinese versions are available with `.zh-CN.md` suffix.

## Repository Layout

```text
.
+-- docs/       Board-level notes shared by all examples
+-- examples/   Runnable ESP-IDF examples, each with its own docs
```

Each example is self-contained:

```text
examples/05-es8389-i2s-playback/
+-- README.md
+-- README.zh-CN.md
+-- docs/
+-- CMakeLists.txt
`-- main/
```

## Notes

- Generated `build/` directories are not tracked.
- Managed components are downloaded by ESP-IDF when needed.
- GMF examples are source snapshots for reading. To build them exactly as verified, use the full `esp-gmf` workspace and run the board manager command described in the example docs.

## License

MIT.
