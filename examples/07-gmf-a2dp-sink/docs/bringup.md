# Bring-Up: Phone A2DP Music Playback

This section has one goal: make the phone find the board over Bluetooth, connect to it, and play phone music through the onboard speaker.

## Hardware

No external module is needed. This test uses the onboard ESP32-S31-Korvo-1 audio path.

Audio output path:

```text
Phone
  |
  | Classic Bluetooth / A2DP
  v
ESP32-S31
  |
  | I2S STD TX
  v
ES8389 DAC
  |
  v
NS4150 amplifier
  |
  v
Onboard speaker connector
```

Relevant pins:

```text
GPIO0 -> I2C SDA
GPIO1 -> I2C SCL
GPIO3 -> I2S BCLK
GPIO4 -> I2S LRCLK / WS
GPIO5 -> I2S DOUT
GPIO6 -> I2S DIN
GPIO7 -> PA_CTRL
```

## Verified Environment

```text
Board:      ESP32-S31-Korvo-1 V1.1
Module:     ESP32-S31-WROOM-3
Port:       /dev/ttyUSB0
ESP-IDF:    v6.1-dev-5769-gfb14a3e7f45
IDF_PATH:   $IDF_PATH
Target:     esp32s31
GMF:        https://github.com/espressif/esp-gmf
BT name:    ESP32S31_A2DP
```

`esp32s31` is still a preview target in this ESP-IDF version, so use `--preview` with `idf.py`.

## Create The Verification Directory

Start from the workspace root:

```bash
cd /path/to/esp32s31-workspace
mkdir -p 07-gmf-a2dp-sink
git clone --depth 1 https://github.com/espressif/esp-gmf.git 07-gmf-a2dp-sink/esp-gmf
```

Enter the example:

```bash
cd gmf-work/07-gmf-a2dp-sink/esp-gmf/packages/esp_bt_audio/examples/bt_audio
```

## Local Changes Used In This Test

To make the board easy to find from a phone, the Bluetooth name was fixed to:

```text
ESP32S31_A2DP
```

The code is in `main/main.c`:

```c
#define BT_UI_DEVICE_NAME             "ESP32S31_A2DP"
```

The Bluedroid host configuration uses this name directly:

```c
esp_bt_audio_host_bluedroid_cfg_t host_cfg = ESP_BT_AUDIO_HOST_BLUEDROID_CFG_DEFAULT();
snprintf(host_cfg.dev_name, sizeof(host_cfg.dev_name), "%s", BT_UI_DEVICE_NAME);
ESP_LOGI(TAG, "Bluetooth device name: %s", host_cfg.dev_name);
host_config = &host_cfg;
```

This test also adds a dedicated A2DP Sink defaults file:

```text
sdkconfig.defaults.esp32s31.a2dp_sink
```

It does the following:

- Uses 16MB flash.
- Uses `partitions_esp32s31.csv`, which has enough app space.
- Enables Classic Bluetooth / Bluedroid.
- Enables A2DP Sink and AVRCP.
- Disables LE Audio.
- Disables the LCD UI, which is not needed for this test.

## Load ESP-IDF

```bash
source /path/to/esp-idf/export.sh
idf.py --version
```

Expected version:

```text
ESP-IDF v6.1-dev-5769-gfb14a3e7f45
```

## Select The Defaults File

After opening a new shell, set:

```bash
export SDKCONFIG_DEFAULTS=sdkconfig.defaults.esp32s31.a2dp_sink
```

If this is skipped, the build may use the factory S31 classic defaults. That configuration enables the LCD UI by default and can hit board-manager managed symbol conflicts with the current board manager version.

## Set Target And Board

```bash
idf.py --preview set-target esp32s31
idf.py --preview bmgr -b esp32_s31_korvo1
```

After `bmgr` succeeds, the project gets:

```text
components/gen_bmgr_codes/
```

If board manager auto-fixes some `CONFIG_ESP_BOARD_*` symbols, that is expected. It fills in the I2S, I2C, GPIO, audio codec, and other board support required by ESP32-S31-Korvo-1.

## Build

```bash
idf.py --preview build
```

The verified build generated:

```text
build/bt_audio.bin
```

Recorded size:

```text
bt_audio.bin binary size 0x2a1800 bytes.
Smallest app partition is 0x800000 bytes.
0x55e800 bytes (67%) free.
```

The first build takes a while because this example pulls in many GMF, Bluetooth, and audio-processing components.

## Flash And Monitor

```bash
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

Exit monitor:

```text
Ctrl + ]
```

If your serial port is not `/dev/ttyUSB0`:

```bash
ls -l /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```

## Phone Connection

Open Bluetooth settings on the phone and search for:

```text
ESP32S31_A2DP
```

After connecting, play music from the phone. This has been verified to output audio from the board speaker.

## Expected Logs

First check audio codec initialization:

```text
PERIPH_I2S: I2S[0] STD,  TX, ws: 4, bclk: 3, dout: 5, din: 6
ES8389: Work in Slave mode
DEV_AUDIO_CODEC: Successfully initialized codec: audio_dac
Adev_Codec: Open codec device OK
```

Then check the Bluetooth name and A2DP Sink:

```text
BT_AUD_EXAMPLE: Bluetooth device name: ESP32S31_A2DP
BT_AUD_A2D_SINK: A2DP sink: initialized
BT_AUD_HOST: Setting bluedroid scan mode: connectable true, discoverable true
```

After these lines appear, the phone should be able to discover `ESP32S31_A2DP`.

When the phone starts playback, logs usually include stream and pipeline activity:

```text
Stream state changed
Prepare bt to codec pipeline
[bt2codec pipeline] state
```

## Known Logs

Startup may show SD card and touch errors:

```text
Failed to initialize device: fs_sdcard
No LCD touch found on I2C bus
Failed to initialize device: lcd_touch
```

A2DP Sink playback does not depend on SD card or touch. These logs did not affect phone connection or music playback in the verified run.

You may also see:

```text
gpio: conflict found for GPIO[7]
```

This did not block PA enable or playback in the verified run.

## Common Issues

Phone cannot find the board:

- Make sure the flashed project is `bt_audio` under `07-gmf-a2dp-sink`.
- Check for `Bluetooth device name: ESP32S31_A2DP`.
- Check for `connectable true, discoverable true`.
- Refresh the phone Bluetooth page, or turn Bluetooth off and on again.
- If the phone paired with an older name before, delete the old pairing record and scan again.

Connected but no sound:

- Make sure phone media volume is not zero.
- Make sure phone audio output is switched to `ESP32S31_A2DP`.
- Check for `A2DP sink: initialized`.
- Check for `Adev_Codec: Open codec device OK`.
- Re-run tutorial 06 to verify the ES8389/amplifier/speaker path if needed.

Build fails with board manager managed symbol errors:

- Do not use `sdkconfig.defaults.esp32s31.classic` directly for this test.
- Use the added defaults file:

```bash
export SDKCONFIG_DEFAULTS=sdkconfig.defaults.esp32s31.a2dp_sink
```

Then rebuild from a clean configuration:

```bash
rm -rf build sdkconfig
idf.py --preview set-target esp32s31
idf.py --preview bmgr -b esp32_s31_korvo1
idf.py --preview build
```
