# Code Walkthrough: I2S STD + ES8389 + PA_CTRL

Run [bringup.md](bringup.md) first and confirm that the speaker produces sound.

This demo is not a full music player. It is a minimal audio-output path:

```text
ESP32-S31 generates PCM test tone
    |
    v
I2S0 STD TX
    |
    v
ES8389 DAC
    |
    v
NS4150 amplifier
    |
    v
speaker
```

## Files

Source snapshot:

```text
i2s_audio_playback/
+-- CMakeLists.txt
+-- README.md
+-- dependencies.lock
+-- main/
|   +-- CMakeLists.txt
|   +-- idf_component.yml
|   `-- i2s_audio_playback_main.c
`-- sdkconfig
```

Main logic:

```text
main/i2s_audio_playback_main.c
```

Managed component dependency:

```yaml
dependencies:
  espressif/esp_codec_dev: "^1.3.6"
```

`esp_codec_dev` wraps ES8389 register initialization, codec open, volume control, mute control, and PCM writes.

## Program Flow

```text
app_main()
    |
    +-- init_i2s()
    |       |
    |       +-- i2s_new_channel()
    |       +-- i2s_channel_init_std_mode()
    |       `-- i2s_channel_enable()
    |
    +-- init_codec()
    |       |
    |       +-- i2c_new_master_bus()
    |       +-- audio_codec_new_i2c_ctrl()
    |       +-- audio_codec_new_i2s_data()
    |       +-- es8389_codec_new()
    |       +-- esp_codec_dev_new()
    |       +-- esp_codec_dev_open()
    |       +-- esp_codec_dev_set_out_vol()
    |       `-- esp_codec_dev_set_out_mute(false)
    |
    `-- while (1)
            |
            +-- play_test_tone()
            `-- vTaskDelay(2000 ms)
```

PCM data path:

```text
fill_1khz_stereo_tone()
    |
    v
int16_t pcm[frames * 2]
    |
    v
esp_codec_dev_write()
    |
    v
audio_codec_new_i2s_data()
    |
    v
I2S0 DOUT(GPIO5)
    |
    v
ES8389 DAC
```

## Pin Definitions

The hardware pins are defined near the top of the file:

```c
#define I2C_SDA_GPIO GPIO_NUM_0
#define I2C_SCL_GPIO GPIO_NUM_1

#define I2S_BCLK_GPIO GPIO_NUM_3
#define I2S_WS_GPIO GPIO_NUM_4
#define I2S_DOUT_GPIO GPIO_NUM_5

#define PA_CTRL_GPIO GPIO_NUM_7
```

There is no `I2S_MCLK_GPIO GPIO_NUM_2` in the fixed version. That is intentional.

This matches the GMF board-manager configuration that already produced sound:

```yaml
pins:
  mclk: -1
  bclk: 3
  ws: 4
  dout: 5
  din: 6

mclk_enabled: false
```

## Audio Parameters

```c
#define SAMPLE_RATE_HZ 48000
#define TONE_HZ 1000
#define TONE_AMPLITUDE 12000
#define CHANNEL_COUNT 2
#define CHANNEL_MASK 0x03
#define MCLK_MULTIPLE 256
#define TEST_VOLUME 65
#define TONE_SECONDS 5
#define TONE_BUFFER_FRAMES 256
```

Meaning:

| Parameter | Meaning |
| --- | --- |
| `SAMPLE_RATE_HZ` | 48 kHz sample rate |
| `TONE_HZ` | 1 kHz test tone |
| `TONE_AMPLITUDE` | PCM amplitude, below full scale |
| `CHANNEL_COUNT` | stereo |
| `CHANNEL_MASK` | `0x03`, left and right enabled |
| `TEST_VOLUME` | codec output volume |
| `TONE_SECONDS` | beep duration per loop |

For `48 kHz / 16-bit / stereo`, BCLK is:

```text
48000 * 16 * 2 = 1.536 MHz
```

## I2S Initialization

Function:

```c
static esp_err_t init_i2s(void)
```

Create a TX channel:

```c
i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_PORT, I2S_ROLE_MASTER);
chan_cfg.auto_clear = true;
i2s_new_channel(&chan_cfg, &s_tx_handle, NULL);
```

Only TX is needed for this playback test, so the RX handle is `NULL`.

Configure standard I2S mode:

```c
i2s_std_config_t std_cfg = {
    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE_HZ),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,
                                                    I2S_SLOT_MODE_STEREO),
    .gpio_cfg = {
        .mclk = I2S_GPIO_UNUSED,
        .bclk = I2S_BCLK_GPIO,
        .ws = I2S_WS_GPIO,
        .dout = I2S_DOUT_GPIO,
        .din = I2S_GPIO_UNUSED,
    },
};
```

The two important details:

- `I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG` selects the common 2-channel standard I2S format.
- `.mclk = I2S_GPIO_UNUSED` keeps MCLK disabled, matching the verified GMF setup.

Then the code makes the slot selection explicit:

```c
std_cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_BOTH;
std_cfg.slot_cfg.ws_width = I2S_DATA_BIT_WIDTH_16BIT;
```

Finally:

```c
i2s_channel_init_std_mode(s_tx_handle, &std_cfg);
i2s_channel_enable(s_tx_handle);
```

## ES8389 Initialization

Function:

```c
static esp_codec_dev_handle_t init_codec(void)
```

Create the I2C bus:

```c
i2c_master_bus_config_t i2c_cfg = {
    .i2c_port = I2C_PORT,
    .sda_io_num = I2C_SDA_GPIO,
    .scl_io_num = I2C_SCL_GPIO,
    .clk_source = I2C_CLK_SRC_DEFAULT,
    .glitch_ignore_cnt = 7,
    .flags.enable_internal_pullup = true,
};
i2c_new_master_bus(&i2c_cfg, &i2c_bus);
```

Create the codec control interface over I2C:

```c
audio_codec_i2c_cfg_t codec_i2c_cfg = {
    .port = I2C_PORT,
    .addr = ES8389_CODEC_DEFAULT_ADDR,
    .bus_handle = i2c_bus,
};
const audio_codec_ctrl_if_t *ctrl_if = audio_codec_new_i2c_ctrl(&codec_i2c_cfg);
```

`ES8389_CODEC_DEFAULT_ADDR` is `0x20`, the 8-bit write address. In a normal 7-bit I2C scan, the same device appears as `0x10`.

Create the I2S data interface:

```c
audio_codec_i2s_cfg_t codec_i2s_cfg = {
    .port = I2S_PORT,
    .rx_handle = NULL,
    .tx_handle = s_tx_handle,
};
const audio_codec_data_if_t *data_if = audio_codec_new_i2s_data(&codec_i2s_cfg);
```

This demo only plays audio, so `rx_handle = NULL`.

## Key ES8389 Settings

```c
es8389_codec_cfg_t es8389_cfg = {
    .ctrl_if = ctrl_if,
    .gpio_if = gpio_if,
    .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
    .pa_pin = PA_CTRL_GPIO,
    .pa_reverted = false,
    .master_mode = false,
    .use_mclk = false,
    .digital_mic = false,
    .invert_mclk = false,
    .invert_sclk = false,
    .hw_gain = {
        .pa_voltage = 5.0,
        .codec_dac_voltage = 3.3,
    },
    .mclk_div = MCLK_MULTIPLE,
};
```

Fields worth checking first:

| Field | Value | Meaning |
| --- | --- | --- |
| `codec_mode` | `DAC` | playback only |
| `pa_pin` | GPIO7 | controls NS4150 `CTRL` |
| `pa_reverted` | `false` | PA is active high |
| `master_mode` | `false` | ES8389 is I2S slave |
| `use_mclk` | `false` | no MCLK |

`pa_reverted = false` matters because the NS4150 `CTRL` pin is pulled down by default in hardware. GPIO7 must drive it high to enable the amplifier. The measured working level was 3.3 V.

`use_mclk = false` also matters. The earlier manual version enabled MCLK and forced TDM-related ES8389 registers, but ES8389 produced no analog output. The GMF path proved that the board should be driven as standard I2S without MCLK.

## Opening The Codec

```c
esp_codec_dev_sample_info_t sample_cfg = {
    .bits_per_sample = 16,
    .channel = CHANNEL_COUNT,
    .channel_mask = CHANNEL_MASK,
    .sample_rate = SAMPLE_RATE_HZ,
    .mclk_multiple = MCLK_MULTIPLE,
};
esp_codec_dev_open(codec, &sample_cfg);
esp_codec_dev_set_out_vol(codec, TEST_VOLUME);
esp_codec_dev_set_out_mute(codec, false);
```

This initializes ES8389 with the sample format, sets volume, and unmutes output.

The application does not write ES8389 registers directly. Keep the default `esp_codec_dev` path until there is a specific reason to tune analog gain, input routing, or a special serial format.

## Test Tone Generation

The demo does not read a WAV file or decode MP3. It generates PCM samples in RAM:

```c
static int16_t make_triangle_sample(size_t frame_index)
```

The waveform is a triangle wave:

```text
-12000 -> +12000 -> -12000
```

This is simple, deterministic, and avoids `sinf()` or extra math-library linking. It is less smooth than a sine wave, but good enough for hardware bring-up.

The stereo buffer is filled like this:

```c
static void fill_1khz_stereo_tone(int16_t *buffer, size_t frames)
{
    static size_t frame_index;

    for (size_t i = 0; i < frames; i++) {
        int16_t sample = make_triangle_sample(frame_index++);
        buffer[i * CHANNEL_COUNT] = sample;
        buffer[i * CHANNEL_COUNT + 1] = sample;
    }
}
```

Left and right channels receive the same sample.

## Writing Audio Data

```c
static void play_test_tone(esp_codec_dev_handle_t codec)
{
    int16_t pcm[TONE_BUFFER_FRAMES * CHANNEL_COUNT];
    const int loops = (SAMPLE_RATE_HZ * TONE_SECONDS) / TONE_BUFFER_FRAMES;

    for (int i = 0; i < loops; i++) {
        fill_1khz_stereo_tone(pcm, TONE_BUFFER_FRAMES);
        esp_codec_dev_write(codec, pcm, sizeof(pcm));
    }
}
```

Each write contains:

```text
256 frames * 2 channels * 16 bit = 1024 bytes
```

`esp_codec_dev_write()` sends the PCM data to the I2S TX channel.

Main loop:

```c
while (1) {
    play_test_tone(codec);
    vTaskDelay(pdMS_TO_TICKS(2000));
}
```

So the user hears 5 seconds of tone followed by 2 seconds of silence.

## Why The Earlier Version Was Silent

The earlier manual attempt used:

```text
16 kHz
TDM
4 slots
MCLK on GPIO2
manual ES8389 TDM / DSP-A / DSP-B register writes
```

The scope showed BCLK, LRCLK, and DOUT activity, but ES8389 LOUT/ROUT had no analog waveform and NS4150 had no useful audio input.

The GMF checks changed the direction:

- `06-gmf-es8389-playback` played embedded audio.
- `07-gmf-a2dp-sink` played music from a phone over Bluetooth A2DP.

Those two tests proved that the hardware path works. The board-manager configuration showed the correct software path:

```text
format: std-out
mclk: -1
mclk_enabled: false
ES8389 slave mode
PA active_level: 1
```

So the fix for 05 was to stop tuning TDM registers and return to the verified standard I2S output path.

## Where To Modify Next

Change output volume:

```c
#define TEST_VOLUME 65
```

Change tone frequency:

```c
#define TONE_HZ 1000
```

Prefer frequencies that divide `SAMPLE_RATE_HZ`, such as 500, 1000, or 2000 Hz.

To play WAV data:

- Keep `init_i2s()`.
- Keep `init_codec()`.
- Replace `fill_1khz_stereo_tone()` with a WAV PCM reader.
- Make the WAV sample rate, bit depth, and channel count match `esp_codec_dev_open()`, or add conversion code.

To record audio:

- Add an RX I2S channel.
- Do not use DAC-only codec mode.
- Use GPIO6 as I2S DIN.
- Enable the ES8389 ADC path.

Recording should be a separate demo because it changes the codec mode and the data path.
