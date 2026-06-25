# Bring-Up: Manual I2S Test Tone

This page gets `05-es8389-i2s-playback` running on ESP32-S31-Korvo-1 and makes the onboard speaker play a 1 kHz test tone.

## Hardware

No external module is needed. This demo uses the onboard ES8389 codec, NS4150 power amplifier, and speaker connector.

Relevant pins:

```text
ES8389 I2C:
GPIO0 -> I2C SDA
GPIO1 -> I2C SCL

ES8389 I2S:
GPIO3 -> BCLK
GPIO4 -> LRCLK / WS
GPIO5 -> DOUT, ESP32-S31 to ES8389 DAC

PA:
GPIO7 -> PA_CTRL, enables the NS4150 amplifier
```

This version does not output MCLK on GPIO2:

```text
GPIO2 / MCLK -> unused
```

That is one of the key fixes.

## Verified Environment

```text
Board:      ESP32-S31-Korvo-1 V1.1
Module:     ESP32-S31-WROOM-3
Port:       /dev/ttyUSB0
ESP-IDF:    v6.2
IDF_PATH:   $IDF_PATH
Target:     esp32s31
```

`esp32s31` is still a preview target in this ESP-IDF version, so keep `--preview` in the commands.

## Enter The Project

From the active development project:

```bash
cd examples/05-es8389-i2s-playback
```

Or from the source snapshot in the notes directory:

```bash
cd examples/05-es8389-i2s-playback
```

The notes snapshot does not include `build/` or `managed_components/`. On the first build, ESP-IDF downloads `esp_codec_dev` from `main/idf_component.yml`.

## Load ESP-IDF

```bash
source /path/to/esp-idf/export.sh
idf.py --version
```

Version used for this run:

```text
ESP-IDF v6.2
```

## Set The Target

Run this once for a fresh project:

```bash
idf.py --preview set-target esp32s31
```

If the project already has a correct `sdkconfig`, this step does not need to be repeated.

## Build

```bash
idf.py --preview build
```

Expected output artifact:

```text
build/i2s_audio_playback.bin
```

Recorded size from this run:

```text
i2s_audio_playback.bin binary size 0x3f600 bytes.
Smallest app partition is 0x100000 bytes.
0xc0a00 bytes (75%) free.
```

## Flash

```bash
idf.py --preview -p /dev/ttyUSB0 flash
```

To flash and watch logs:

```bash
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

Exit monitor:

```text
Ctrl + ]
```

If the serial port is not `/dev/ttyUSB0`, check available ports:

```bash
ls -l /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```

## Expected Result

After flashing, the onboard speaker plays a repeating 1 kHz test tone:

```text
beep for 5 seconds
pause for 2 seconds
beep for 5 seconds
pause for 2 seconds
...
```

The important log lines are:

```text
I2S STD TX: BCLK GPIO3, WS GPIO4, DOUT GPIO5, MCLK disabled, 48000 Hz stereo 16-bit
ES8389 DAC opened at 8-bit I2C address 0x20, PA GPIO7 active high, volume 65
Playing 1000 Hz stereo test tone for 5 seconds
Tone finished
```

If these logs appear and the speaker beeps, the demo is working.

## Oscilloscope Reference

This version uses `48 kHz / 16-bit / stereo`, so the expected signals are:

```text
GPIO4 WS/LRCLK: 48 kHz
GPIO3 BCLK:     1.536 MHz = 48000 * 16 * 2
GPIO5 DOUT:     changing audio data
GPIO7 PA_CTRL:  3.3 V
GPIO2 MCLK:     no output
```

Exact waveforms depend on trigger setup, probe grounding, and scope sample rate. Check frequency first, then confirm that DOUT is changing.

## Troubleshooting

No sound: first confirm that the flashed project is 05:

```bash
pwd
```

It should be one of these:

```text
05-es8389-i2s-playback
examples/05-es8389-i2s-playback
```

Then check PA_CTRL:

```text
GPIO7 / PA_CTRL should be 3.3 V
```

If PA_CTRL is low, NS4150 is disabled and the speaker will be silent.

Then check I2S:

```text
GPIO3 BCLK should be about 1.536 MHz
GPIO4 WS should be about 48 kHz
GPIO5 DOUT should carry changing data
GPIO2 MCLK should have no output
```

If you see MCLK, TDM, 4 slots, or 16 kHz again, the board is not running this fixed version.

Component download failure:

- Check network access.
- Run `idf.py --preview build` again.
- `esp_codec_dev` is managed by `main/idf_component.yml`; do not copy it manually into the project.

Serial port busy:

- Close other monitor sessions.
- Replug the board.
- Run `idf.py --preview -p /dev/ttyUSB0 flash` again.
