# Code Walkthrough: GMF A2DP Sink

Run [bringup.md](bringup.md) first and confirm that the phone can connect to `ESP32S31_A2DP` and play music. Then read this file.

This example is more complex than tutorial 06. Tutorial 06 reads embedded audio from flash and plays it. This test receives audio streamed from a phone over Bluetooth, then sends it through a GMF pipeline to the ES8389 output path.

## Files

Factory example:

```text
bt_audio/
├── CMakeLists.txt
├── main/
│   ├── CMakeLists.txt
│   ├── Kconfig.projbuild
│   ├── idf_component.yml
│   ├── main.c
│   ├── pool_reg.c
│   ├── pool_reg.h
│   ├── stream_proc.c
│   ├── stream_proc.h
│   ├── cmd_reg.c
│   ├── cmd_reg.h
│   └── codec_defs.h
├── partitions_esp32s31.csv
├── sdkconfig.defaults.esp32s31.a2dp_sink
└── README_CN.md
```

Main files for this test:

```text
main/main.c          Bluetooth host, board manager, event callback, CLI
main/pool_reg.c      registers GMF elements and IO types
main/stream_proc.c   binds Bluetooth streams to GMF pipelines
main/codec_defs.h    codec output sample rate, channel count, and related defines
```

## Data Path

```text
Phone music app
    |
    v
Classic Bluetooth A2DP
    |
    v
esp_bt_audio
    |
    v
esp_gmf_io_bt
    |
    v
aud_dec          SBC/LC3 decoder, A2DP is commonly SBC
    |
    v
aud_asrc         sample-rate/channel adaptation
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

In the code, this is the `bt2codec` pipeline.

## Startup Flow

```text
app_main()
    |
    +-- nvs_flash_init()
    |
    +-- esp_board_manager_init()
    |       |
    |       +-- initialize I2C/I2S/GPIO/ADC peripherals
    |       +-- initialize audio_dac: ES8389 DAC + PA_CTRL
    |       `-- initialize audio_adc: ES8389 ADC
    |
    +-- open audio_dac / audio_adc
    |
    +-- esp_gmf_pool_init()
    |
    +-- pool_reg()
    |       |
    |       +-- register aud_dec / aud_enc
    |       +-- register aud_rate_cvt / aud_ch_cvt / aud_bit_cvt / aud_asrc
    |       +-- register io_codec_dev
    |       `-- register io_bt
    |
    +-- stream_proc_init()
    |       |
    |       +-- create bt2codec pipeline
    |       +-- create codec2bt pipeline
    |       `-- create local2bt pipeline
    |
    +-- initialize Classic BT controller
    |
    +-- configure Bluedroid host, device name ESP32S31_A2DP
    |
    +-- esp_bt_audio_init()
    |
    +-- esp_bt_audio_classic_set_scan_mode(true, true)
    |
    `-- cli_init()
```

For this test, the active path is:

```text
Phone -> bt2codec pipeline -> ES8389 DAC
```

`codec2bt` and `local2bt` are kept by the general-purpose example for HFP / A2DP Source use cases.

## Bluetooth Name

The Bluetooth name is fixed for easier phone discovery:

```c
#define BT_UI_DEVICE_NAME             "ESP32S31_A2DP"
```

It is written into the Bluedroid host config:

```c
esp_bt_audio_host_bluedroid_cfg_t host_cfg = ESP_BT_AUDIO_HOST_BLUEDROID_CFG_DEFAULT();
snprintf(host_cfg.dev_name, sizeof(host_cfg.dev_name), "%s", BT_UI_DEVICE_NAME);
ESP_LOGI(TAG, "Bluetooth device name: %s", host_cfg.dev_name);
host_config = &host_cfg;
```

Startup log:

```text
BT_AUD_EXAMPLE: Bluetooth device name: ESP32S31_A2DP
```

Search for this name from the phone.

## A2DP Sink Role

Role selection is in `main/Kconfig.projbuild`:

```text
GMF_EXAMPLE_A2DP_SINK
GMF_EXAMPLE_A2DP_SOURCE
```

This test selects:

```text
CONFIG_GMF_EXAMPLE_A2DP_SINK=y
# CONFIG_GMF_EXAMPLE_A2DP_SOURCE is not set
```

`main.c` turns this into Classic BT roles:

```c
#ifdef CONFIG_GMF_EXAMPLE_A2DP_SINK
    roles |= ESP_BT_AUDIO_CLASSIC_ROLE_A2DP_SNK;
#endif
```

Then `esp_bt_audio_init()` receives the role config:

```c
esp_bt_audio_config_t bt_config = {
    .host_config = host_config,
    .event_cb = bt_audio_event_cb,
    .event_user_ctx = NULL,
    .classic.roles = get_classic_roles(),
};

ESP_ERROR_CHECK(esp_bt_audio_init(&bt_config));
```

After initialization, the board is made connectable and discoverable:

```c
ESP_ERROR_CHECK(esp_bt_audio_classic_set_scan_mode(true, true));
```

That is why the phone can discover `ESP32S31_A2DP`.

## GMF Pool

`pool_reg.c` registers GMF elements and IO types used by the example.

Audio elements:

```text
aud_dec       audio decoder
aud_enc       audio encoder
aud_rate_cvt  sample-rate converter
aud_ch_cvt    channel converter
aud_bit_cvt   bit-depth converter
aud_aec       echo cancellation, useful for call scenarios
aud_asrc      asynchronous sample-rate converter
```

IO types:

```text
io_codec_dev  read/write ES8389
io_file       file input/output
io_bt         Bluetooth stream input/output
```

For A2DP Sink, the important path is:

```text
io_bt(reader) -> aud_dec -> aud_asrc -> io_codec_dev(writer)
```

## Stream State Machine

After Bluetooth connection, audio data does not start immediately. When the phone starts streaming, `esp_bt_audio` creates a stream and reports state changes to the application.

The event entry is in `main.c`:

```c
case ESP_BT_AUDIO_EVENT_STREAM_STATE_CHG: {
    esp_bt_audio_event_stream_st_t *stream_state = event_data;
    stream_proc_state_chg(stream_state->stream_handle, stream_state->state);
    break;
}
```

The real handling is in `stream_proc.c`:

```c
void stream_proc_state_chg(esp_bt_audio_stream_handle_t stream,
                           esp_bt_audio_stream_state_t state)
```

State flow:

```text
ALLOCATED
    |
    +-- stream_proc_prepare()
    |       |
    |       +-- check stream direction
    |       +-- A2DP Sink: select bt2codec_pipe
    |       +-- bind Bluetooth stream to io_bt
    |       +-- configure decoder from codec_info
    |       `-- configure ASRC output for ES8389
    |
STARTED
    |
    +-- stream_proc_post_pipeline_action(... RUN)
    |
STOPPED
    |
    +-- stop and reset pipeline
    |
RELEASED
    |
    `-- release stream resources
```

## bt2codec Pipeline

When the stream direction is Sink, Bluetooth audio flows into this device:

```c
if (dir == ESP_BT_AUDIO_STREAM_DIR_SINK) {
    ESP_LOGI(TAG, "Prepare bt to codec pipeline");
    user_d->pipe = bt2codec_pipe;
    esp_gmf_io_bt_set_stream(ESP_GMF_PIPELINE_GET_IN_INSTANCE(user_d->pipe), stream);
    ...
}
```

`ESP_BT_AUDIO_STREAM_DIR_SINK` is from the Bluetooth role point of view: this device is the sink and receives audio from the phone.

The decoder is configured from the codec negotiated with the phone:

```c
esp_bt_audio_stream_codec_info_t codec_info = {0};
esp_bt_audio_stream_get_codec_info(stream, &codec_info);

esp_audio_simple_dec_cfg_t simple_dec_cfg = {
    .dec_type = codec_info.codec_type == ESP_BT_AUDIO_STREAM_CODEC_SBC ?
                ESP_AUDIO_TYPE_SBC : ESP_AUDIO_TYPE_LC3,
    .dec_cfg = codec_info.codec_cfg,
    .cfg_size = codec_info.cfg_size,
};
esp_gmf_audio_dec_reconfig(user_d->pipe->head_el, &simple_dec_cfg);
```

Classic Bluetooth A2DP commonly uses SBC. The example also keeps a more general LC3-capable path.

Then ASRC adapts the Bluetooth audio format to the DAC output format:

```c
stream_proc_set_asrc_dest(user_d->pipe,
                          0,
                          CODEC_DAC_SAMPLE_RATE,
                          __builtin_popcount(codec_info.channels),
                          CODEC_DAC_CHANNELS,
                          bt2codec_asrc_weight,
                          STREAM_PROC_ASRC_MAX_WEIGHT_LEN);
```

Finally the pipeline is started:

```c
stream_proc_post_pipeline_action(user_d->pipe, STREAM_PROC_PIPELINE_RUN);
```

## ES8389 Output

ES8389 is not initialized by hand-written register code in the Bluetooth example. It still goes through board manager:

```c
ESP_ERROR_CHECK(esp_board_manager_init());
```

Startup logs show the same output path verified in tutorial 06:

```text
PERIPH_I2S: I2S[0] STD,  TX, ws: 4, bclk: 3, dout: 5, din: 6
ES8389: Work in Slave mode
DEV_AUDIO_CODEC: Successfully initialized codec: audio_dac
Adev_Codec: Open codec device OK
```

This is the reason this test was quick to bring up: the input side is Bluetooth, but the codec output side reuses the factory board manager path already verified earlier.

## Why UI Is Disabled

The factory S31 classic defaults enable an LVGL UI and bring in LCD/touch devices.

The goal of this test is only:

```text
Phone A2DP -> board speaker
```

The screen UI is not required. To reduce variables, this test adds:

```text
sdkconfig.defaults.esp32s31.a2dp_sink
```

and disables:

```text
# CONFIG_EXAMPLE_BT_UI_ENABLE is not set
```

The phone connects through the normal system Bluetooth UI, with no dependency on the board screen.

## What To Watch While Debugging

Bluetooth name:

```text
BT_AUD_EXAMPLE: Bluetooth device name: ESP32S31_A2DP
```

A2DP Sink:

```text
BT_AUD_A2D_SINK: A2DP sink: initialized
BT_AUD_HOST: Setting bluedroid scan mode: connectable true, discoverable true
```

ES8389:

```text
DEV_AUDIO_CODEC: Successfully initialized codec: audio_dac
Adev_Codec: Open codec device OK
```

After phone playback starts:

```text
Stream state changed
Prepare bt to codec pipeline
Codec Info
```

If the phone connects but there is no sound, check in this order:

```text
Phone media output device
Phone media volume
A2DP stream state
bt2codec pipeline state
Whether ES8389 audio_dac is open
PA_CTRL / speaker path
```

Do not start by assuming a hardware fault. Tutorial 06 and this test both prove the ES8389 + NS4150 path can work.

## Useful Changes

Change Bluetooth name:

```c
#define BT_UI_DEVICE_NAME             "ESP32S31_A2DP"
```

Change it to the desired name, then rebuild and flash.

Volume control:

This example supports AVRCP volume events from the phone:

```c
case ESP_BT_AUDIO_EVENT_VOL_ABSOLUTE:
case ESP_BT_AUDIO_EVENT_VOL_RELATIVE:
```

The code eventually calls:

```c
esp_codec_dev_set_out_vol(codec_handle->codec_dev, cmd.vol);
```

If physical button volume control is added later, reuse this volume control task.

Keep the output path while changing input sources:

For future SD card playback, HTTP playback, or record/playback tests, keep this output path first:

```text
board manager audio_dac -> esp_codec_dev -> ES8389 -> NS4150
```

Then replace only the input side. Debugging stays much easier that way.
