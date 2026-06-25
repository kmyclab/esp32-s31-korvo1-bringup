# Code Walkthrough: GMF Embedded Audio Playback

Run [bringup.md](bringup.md) first and confirm that the speaker plays audio. Then read this file.

The value of this example is not the amount of application code. The important part is that it connects several factory components:

- `esp_board_manager`: initializes ES8389, I2S, I2C, and PA GPIO according to the selected board.
- `esp_codec_dev`: provides a unified codec device interface.
- `esp-gmf`: builds the pipeline for reading, decoding, conversion, and output.
- `esp_embed_tone`: compiles test audio into the firmware image.

## Files

Factory example:

```text
pipeline_play_embed_music/
├── CMakeLists.txt
├── main/
│   ├── CMakeLists.txt
│   ├── idf_component.yml
│   └── play_embed_music.c
├── partitions.csv
├── sdkconfig.defaults
├── sdkconfig.defaults.esp32s31
├── README.md
└── README_CN.md
```

Main logic:

```text
main/play_embed_music.c
```

Board manager configuration:

```text
managed_components/espressif__esp_board_manager/boards/esp32_s31_korvo1/
├── board_peripherals.yaml
└── board_devices.yaml
```

## Data Path

```text
Embedded MP3 resource
    |
    v
io_embed_flash
    |
    v
aud_dec          MP3 decoder
    |
    v
aud_bit_cvt      bit-depth conversion
    |
    v
aud_rate_cvt     sample-rate conversion
    |
    v
aud_ch_cvt       channel conversion
    |
    v
io_codec_dev
    |
    v
esp_codec_dev
    |
    v
ES8389 DAC
    |
    v
NS4150 amplifier
    |
    v
Speaker
```

## Program Flow

```text
app_main()
    |
    +-- playback_peripheral_init()
    |       |
    |       +-- esp_board_manager_init_device_by_name(audio_dac)
    |       +-- esp_board_manager_get_device_handle(audio_dac)
    |       +-- esp_codec_dev_set_out_vol()
    |       `-- esp_codec_dev_open()
    |
    +-- esp_gmf_pool_init()
    |
    +-- register default IO / codec / audio effects
    |
    +-- esp_gmf_pool_new_pipeline()
    |       |
    |       `-- io_embed_flash -> aud_dec -> aud_bit_cvt -> aud_rate_cvt -> aud_ch_cvt -> io_codec_dev
    |
    +-- set input URI to embed://tone/1
    |
    +-- create GMF task and bind it to the pipeline
    |
    +-- register pipeline event callback
    |
    +-- esp_gmf_pipeline_run()
    |
    +-- wait for FINISHED / STOPPED / ERROR
    |
    `-- release pipeline, pool, codec, and board device
```

## Peripheral Initialization

Entry point:

```c
static int playback_peripheral_init(esp_codec_dev_handle_t *out_handle)
```

Key call:

```c
int ret = esp_board_manager_init_device_by_name(ESP_BOARD_DEVICE_NAME_AUDIO_DAC);
```

This does more than initialize one C object. Based on the `esp32_s31_korvo1` board configuration, it brings up the peripherals required by `audio_dac`:

```text
audio_dac
    |
    +-- gpio_pa_control  GPIO7, PA_CTRL
    +-- i2s_audio_out    I2S0 STD TX
    `-- i2c_master       GPIO0/GPIO1, ES8389 control bus
```

Expected logs:

```text
PERIPH_I2S: I2S[0] STD,  TX, ws: 4, bclk: 3, dout: 5, din: 6
PERIPH_GPIO: Initialize success, pin: 7, set the default level: 0
PERIPH_I2C: I2C master bus initialized successfully
ES8389: Work in Slave mode
DEV_AUDIO_CODEC: Successfully initialized codec: audio_dac
```

Get the codec handle:

```c
dev_audio_codec_handles_t *play_dev_handle = NULL;
esp_board_manager_get_device_handle(ESP_BOARD_DEVICE_NAME_AUDIO_DAC,
                                    (void **)&play_dev_handle);
*out_handle = play_dev_handle->codec_dev;
```

The GMF output then writes audio to this `codec_dev`.

## Opening The Codec

```c
esp_codec_dev_sample_info_t fs = {
    .sample_rate = CONFIG_GMF_AUDIO_EFFECT_RATE_CVT_DEST_RATE,
    .channel = CONFIG_GMF_AUDIO_EFFECT_CH_CVT_DEST_CH,
    .bits_per_sample = CONFIG_GMF_AUDIO_EFFECT_BIT_CVT_DEST_BITS,
};
ret = esp_codec_dev_open(*out_handle, &fs);
```

The application does not write ES8389 registers directly and does not configure the I2S channel manually. Codec details are handled by `esp_codec_dev` and board manager.

That is why this path is more stable than a hand-written bring-up: board differences stay in YAML configuration and factory drivers, while the application only uses an `esp_codec_dev_handle_t`.

## GMF Pool

```c
esp_gmf_pool_handle_t pool = NULL;
esp_gmf_pool_init(&pool);
gmf_loader_setup_io_default(pool);
gmf_loader_setup_audio_codec_default(pool);
gmf_loader_setup_audio_effects_default(pool);
ESP_GMF_POOL_SHOW_ITEMS(pool);
```

The pool is a registry of available pipeline items. This example registers default IO, audio codec, and audio effect elements.

Runtime logs list items such as:

```text
IO, TAG:io_codec_dev
IO, TAG:io_embed_flash
EL, TAG:aud_dec
EL, TAG:aud_bit_cvt
EL, TAG:aud_rate_cvt
EL, TAG:aud_ch_cvt
```

## Creating The Pipeline

```c
const char *name[] = {"aud_dec", "aud_bit_cvt", "aud_rate_cvt", "aud_ch_cvt"};
ret = esp_gmf_pool_new_pipeline(pool,
                                "io_embed_flash",
                                name,
                                sizeof(name) / sizeof(char *),
                                "io_codec_dev",
                                &pipe);
```

This builds the data path:

```text
Input IO:     io_embed_flash
Middle items: aud_dec -> aud_bit_cvt -> aud_rate_cvt -> aud_ch_cvt
Output IO:    io_codec_dev
```

Then the opened codec device is attached to the output:

```c
esp_gmf_io_codec_dev_set_dev(ESP_GMF_PIPELINE_GET_OUT_INSTANCE(pipe),
                             playback_handle);
```

## Embedded Audio Source

```c
esp_gmf_pipeline_set_in_uri(pipe,
    esp_embed_tone_url[ESP_EMBED_TONE_FF_16B_1C_44100HZ_MP3]);
```

This example does not play from an SD card or a network stream. It plays an MP3 compiled into the firmware:

```text
embed://tone/1
```

That makes it a good first audio verification test. It removes SD card, filesystem, Wi-Fi, and HTTP variables, leaving the codec and playback path as the main things under test.

## Event Callback

```c
esp_gmf_pipeline_set_event(pipe, _pipeline_event, pipe_sync_evt);
```

Callback:

```c
esp_err_t _pipeline_event(esp_gmf_event_pkt_t *event, void *ctx)
```

When the pipeline stops, finishes, or errors, it sets an event bit:

```c
if ((event->sub == ESP_GMF_EVENT_STATE_STOPPED)
    || (event->sub == ESP_GMF_EVENT_STATE_FINISHED)
    || (event->sub == ESP_GMF_EVENT_STATE_ERROR)) {
    xEventGroupSetBits((EventGroupHandle_t)ctx, PIPELINE_BLOCK_BIT);
}
```

The main task waits here:

```c
xEventGroupWaitBits(pipe_sync_evt,
                    PIPELINE_BLOCK_BIT,
                    pdTRUE,
                    pdFALSE,
                    portMAX_DELAY);
```

So this demo automatically exits the pipeline and releases resources after the embedded clip finishes.

## Factory Audio Configuration

Audio output in `board_peripherals.yaml`:

```yaml
format: std-out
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
```

The biggest difference from the previous hand-written I2S test:

```text
Factory GMF:
I2S STD TX, no MCLK output, ES8389 slave, codec initialized by board manager

Previous hand-written test:
Tried MCLK/TDM/manual register initialization and did not match the factory board adaptation
```

For future custom audio code, do not start by guessing ES8389 registers. A safer route is to reuse board manager, get an `esp_codec_dev_handle_t`, verify stable playback, then gradually replace the GMF input source or pipeline elements.

## Useful Changes

Change volume:

```c
#define PLAYBACK_DEFAULT_VOLUME  80
```

Lower it:

```c
#define PLAYBACK_DEFAULT_VOLUME  50
```

Change pipeline elements:

```c
const char *name[] = {"aud_dec", "aud_bit_cvt", "aud_rate_cvt", "aud_ch_cvt"};
```

Do not remove elements during the first verification. Only simplify this after you know the input audio format exactly matches the codec output format.

Change input source:

Current input:

```text
io_embed_flash
```

Later this can be replaced by an SD card file, HTTP stream, recording input, and so on. When changing the input source, keep the output side as `io_codec_dev + board manager audio_dac` first. That makes debugging much easier.

## What To Watch While Debugging

I2S pins:

```text
PERIPH_I2S: I2S[0] STD,  TX, ws: 4, bclk: 3, dout: 5, din: 6
```

Codec initialization:

```text
ES8389: Work in Slave mode
DEV_AUDIO_CODEC: Successfully initialized codec: audio_dac
```

Codec open:

```text
Adev_Codec: Open codec device OK
```

Playback source:

```text
ESP_GMF_EMBED_FLASH: The read item is 1, embed://tone/1
```

Playback finished:

```text
ESP_GMF_EVENT_STATE_FINISHED
```

If all of these are present but there is no sound, then measure ES8389 output and NS4150 output. If these logs are missing, check board manager and project configuration before probing hardware.
