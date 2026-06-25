# Bring-Up: Play Embedded Audio With GMF

This section has one goal: use the factory GMF example to make the ESP32-S31-Korvo-1 onboard speaker play audio.

## Hardware

No external module is needed. This test uses the onboard audio path.

Relevant connections:

```text
ES8389 I2C:
GPIO0 -> I2C SDA
GPIO1 -> I2C SCL

ES8389 I2S:
GPIO3 -> BCLK
GPIO4 -> LRCLK / WS
GPIO5 -> DOUT, ESP32-S31 to ES8389 DAC
GPIO6 -> DIN,  ES8389 ADC to ESP32-S31

PA:
GPIO7 -> PA_CTRL, NS4150 amplifier enable
```

The factory configuration does not output MCLK from ESP32-S31:

```text
MCLK -> -1
mclk_enabled -> false
```

This is the most important difference in this test.

## Verified Environment

```text
Board:      ESP32-S31-Korvo-1 V1.1
Module:     ESP32-S31-WROOM-3
Port:       /dev/ttyUSB0
ESP-IDF:    v6.1-dev-5769-gfb14a3e7f45
IDF_PATH:   $IDF_PATH
Target:     esp32s31
GMF:        https://github.com/espressif/esp-gmf
```

`esp32s31` is still a preview target in this ESP-IDF version, so use `--preview` with `idf.py`.

## Create The Verification Directory

Start from the workspace root:

```bash
cd /path/to/esp32s31-workspace
mkdir -p 06-gmf-es8389-playback
git clone --depth 1 https://github.com/espressif/esp-gmf.git 06-gmf-es8389-playback/esp-gmf
```

Enter the example:

```bash
cd gmf-work/06-gmf-es8389-playback/esp-gmf/gmf_examples/basic_examples/pipeline_play_embed_music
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

## Set The Target

```bash
idf.py --preview set-target esp32s31
```

## Select The Board

Use the GMF / board manager board adaptation.

This name is easy to get wrong:

```bash
idf.py --preview bmgr -b esp32_s31_korvo_1
```

The correct board name is:

```bash
idf.py --preview bmgr -b esp32_s31_korvo1
```

After this succeeds, the project gets:

```text
components/gen_bmgr_codes/
```

It also downloads managed components such as `esp_board_manager` and `esp_codec_dev`.

## Build

```bash
idf.py --preview build
```

The verified build generated:

```text
build/play_embed_music.bin
```

Recorded size:

```text
play_embed_music.bin binary size 0x188ee0 bytes.
Smallest app partition is 0x300000 bytes.
0x177120 bytes (49%) free.
```

Some Kconfig warnings may appear during the build. If the build finishes without `FAILED` and `build/play_embed_music.bin` is generated, continue to flashing.

## Flash And Monitor

```bash
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

Exit monitor:

```text
Ctrl + ]
```

If your serial port is not `/dev/ttyUSB0`, check it first:

```bash
ls -l /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```

## Expected Result

After flashing, the onboard speaker plays a short embedded audio clip. This has been verified on the board.

Watch for these logs:

```text
Project name:     play_embed_music
PERIPH_I2S: I2S[0] STD,  TX, ws: 4, bclk: 3, dout: 5, din: 6
DEV_AUDIO_CODEC: DAC is ENABLED
PERIPH_GPIO: Initialize success, pin: 7, set the default level: 0
ES8389: Work in Slave mode
DEV_AUDIO_CODEC: Successfully initialized codec: audio_dac
Adev_Codec: Open codec device OK
ESP_GMF_EMBED_FLASH: The read item is 1, embed://tone/1
ESP_GMF_EVENT_STATE_FINISHED
```

`ESP_GMF_EVENT_STATE_FINISHED` means the embedded audio has finished playing.

## Key Factory Board Manager Configuration

Configuration files:

```text
managed_components/espressif__esp_board_manager/boards/esp32_s31_korvo1/
```

Audio output in `board_peripherals.yaml`:

```yaml
i2s_audio_out:
  type: i2s
  role: master
  format: std-out
  config:
    sample_rate_hz: 48000
    data_bit_width: 16
    slot_mode: I2S_SLOT_MODE_STEREO
    slot_mask: I2S_STD_SLOT_BOTH
    ws_width: 16
    pins:
      mclk: -1
      bclk: 3
      ws: 4
      dout: 5
      din: 6
```

ES8389 DAC in `board_devices.yaml`:

```yaml
audio_dac:
  chip: es8389
  type: audio_codec
  config:
    adc_enabled: false
    dac_enabled: true
    dac_max_channel: 2
    dac_channel_mask: "11"
    mclk_enabled: false
  peripherals:
    - name: gpio_pa_control
      gain: 6
      active_level: 1
    - name: i2s_audio_out
    - name: i2c_master
      address: 0x20
      frequency: 400000
```

`address: 0x20` is an 8-bit I2C address. In the common 7-bit form it is `0x10`, which matches the earlier I2C scan result.

## What This Test Proves

The hardware audio path is good:

- ES8389 can be initialized through I2C.
- ES8389 DAC can output audio.
- GPIO7 can control the NS4150 amplifier.
- NS4150, speaker, and power path are working.

The previous hand-written `05-es8389-i2s-playback` failure is therefore more likely a software initialization mismatch than a hardware fault.

The important point: the factory adaptation uses `std-out` and does not output MCLK. If writing a custom I2S / ES8389 example later, first align with this factory configuration, then simplify.

## Common Issues

No sound:

- Make sure `idf.py --preview bmgr -b esp32_s31_korvo1` was executed.
- Make sure the flashed project is `pipeline_play_embed_music`, not the previous `05-es8389-i2s-playback`.
- Check for `Successfully initialized codec: audio_dac`.
- Check for `Adev_Codec: Open codec device OK`.
- Make sure the speaker is connected to the onboard speaker connector and the volume is not too low.

Wrong board name:

```text
esp32_s31_korvo_1
```

Use this instead:

```text
esp32_s31_korvo1
```

Serial port busy:

- Close other monitor sessions.
- Replug the board.
- Run `idf.py --preview -p /dev/ttyUSB0 flash monitor` again.

Log contains `gpio: conflict found for GPIO[7]`:

This did not block playback in the verified run. The later logs still show `audio_dac` initialized and playback finished.
