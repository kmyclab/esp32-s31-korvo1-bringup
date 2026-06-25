# 代码走读：GMF 播放内置音频

先跑通 [bringup.md](bringup.md)，确认喇叭能出声，再看这篇。

这份例程的价值不在于代码量，而在于它把几个原厂组件串起来了：

- `esp_board_manager`：按板型初始化 ES8389、I2S、I2C、PA GPIO。
- `esp_codec_dev`：提供统一 codec 设备接口。
- `esp-gmf`：搭 pipeline，负责读取、解码、格式转换、输出。
- `esp_embed_tone`：把测试音频作为资源编进固件。

## 文件

原厂例程位置：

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

主逻辑在：

```text
main/play_embed_music.c
```

board manager 的板级配置在 managed component 里：

```text
managed_components/espressif__esp_board_manager/boards/esp32_s31_korvo1/
├── board_peripherals.yaml
└── board_devices.yaml
```

## 数据怎么走

```text
内置 MP3 资源
    |
    v
io_embed_flash
    |
    v
aud_dec          解码 MP3
    |
    v
aud_bit_cvt      位宽转换
    |
    v
aud_rate_cvt     采样率转换
    |
    v
aud_ch_cvt       声道转换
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
NS4150 功放
    |
    v
喇叭
```

## 程序流程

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
    +-- 注册默认 IO / codec / audio effects
    |
    +-- esp_gmf_pool_new_pipeline()
    |       |
    |       `-- io_embed_flash -> aud_dec -> aud_bit_cvt -> aud_rate_cvt -> aud_ch_cvt -> io_codec_dev
    |
    +-- 设置播放源 embed://tone/1
    |
    +-- 创建 GMF task 并绑定 pipeline
    |
    +-- 注册 pipeline event callback
    |
    +-- esp_gmf_pipeline_run()
    |
    +-- 等待 FINISHED / STOPPED / ERROR
    |
    `-- 释放 pipeline、pool、codec、board device
```

## 外设初始化

代码入口：

```c
static int playback_peripheral_init(esp_codec_dev_handle_t *out_handle)
```

关键调用：

```c
int ret = esp_board_manager_init_device_by_name(ESP_BOARD_DEVICE_NAME_AUDIO_DAC);
```

这行不是只初始化一个 C 结构体，而是根据 `esp32_s31_korvo1` 的板级配置，把 `audio_dac` 依赖的外设一起拉起来：

```text
audio_dac
    |
    +-- gpio_pa_control  GPIO7, PA_CTRL
    +-- i2s_audio_out    I2S0 STD TX
    `-- i2c_master       GPIO0/GPIO1, ES8389 control bus
```

所以日志里会先后看到：

```text
PERIPH_I2S: I2S[0] STD,  TX, ws: 4, bclk: 3, dout: 5, din: 6
PERIPH_GPIO: Initialize success, pin: 7, set the default level: 0
PERIPH_I2C: I2C master bus initialized successfully
ES8389: Work in Slave mode
DEV_AUDIO_CODEC: Successfully initialized codec: audio_dac
```

拿到 codec handle：

```c
dev_audio_codec_handles_t *play_dev_handle = NULL;
esp_board_manager_get_device_handle(ESP_BOARD_DEVICE_NAME_AUDIO_DAC,
                                    (void **)&play_dev_handle);
*out_handle = play_dev_handle->codec_dev;
```

后面的 GMF 输出端就是往这个 `codec_dev` 写音频。

## 打开 codec

```c
esp_codec_dev_sample_info_t fs = {
    .sample_rate = CONFIG_GMF_AUDIO_EFFECT_RATE_CVT_DEST_RATE,
    .channel = CONFIG_GMF_AUDIO_EFFECT_CH_CVT_DEST_CH,
    .bits_per_sample = CONFIG_GMF_AUDIO_EFFECT_BIT_CVT_DEST_BITS,
};
ret = esp_codec_dev_open(*out_handle, &fs);
```

这里没有手动写 ES8389 寄存器，也没有自己配置 I2S channel。codec 细节交给 `esp_codec_dev` 和 board manager。

这就是它比手写 demo 更稳的地方：板级差异集中在 YAML 配置和原厂驱动里，应用只拿一个 `esp_codec_dev_handle_t`。

## GMF pool

```c
esp_gmf_pool_handle_t pool = NULL;
esp_gmf_pool_init(&pool);
gmf_loader_setup_io_default(pool);
gmf_loader_setup_audio_codec_default(pool);
gmf_loader_setup_audio_effects_default(pool);
ESP_GMF_POOL_SHOW_ITEMS(pool);
```

pool 可以理解成一个组件仓库。例程把默认 IO、音频 codec、音频处理元素注册进去。

运行时日志会列出这些元素：

```text
IO, TAG:io_codec_dev
IO, TAG:io_embed_flash
EL, TAG:aud_dec
EL, TAG:aud_bit_cvt
EL, TAG:aud_rate_cvt
EL, TAG:aud_ch_cvt
```

## 创建 pipeline

```c
const char *name[] = {"aud_dec", "aud_bit_cvt", "aud_rate_cvt", "aud_ch_cvt"};
ret = esp_gmf_pool_new_pipeline(pool,
                                "io_embed_flash",
                                name,
                                sizeof(name) / sizeof(char *),
                                "io_codec_dev",
                                &pipe);
```

这行把数据链路搭出来：

```text
输入 IO:    io_embed_flash
处理中间件: aud_dec -> aud_bit_cvt -> aud_rate_cvt -> aud_ch_cvt
输出 IO:    io_codec_dev
```

然后把前面打开的 codec 设备交给输出端：

```c
esp_gmf_io_codec_dev_set_dev(ESP_GMF_PIPELINE_GET_OUT_INSTANCE(pipe),
                             playback_handle);
```

## 设置内置音频

```c
esp_gmf_pipeline_set_in_uri(pipe,
    esp_embed_tone_url[ESP_EMBED_TONE_FF_16B_1C_44100HZ_MP3]);
```

这次播放的不是 SD 卡文件，也不是网络音频，而是编进固件的 MP3：

```text
embed://tone/1
```

所以这个 demo 很适合做第一轮音频验证。它排除了 SD 卡、文件系统、Wi-Fi、HTTP 这些变量，只测 codec 和播放链路。

## 事件回调

```c
esp_gmf_pipeline_set_event(pipe, _pipeline_event, pipe_sync_evt);
```

回调函数：

```c
esp_err_t _pipeline_event(esp_gmf_event_pkt_t *event, void *ctx)
```

当 pipeline 停止、播放完成或出错时，会设置 event bit：

```c
if ((event->sub == ESP_GMF_EVENT_STATE_STOPPED)
    || (event->sub == ESP_GMF_EVENT_STATE_FINISHED)
    || (event->sub == ESP_GMF_EVENT_STATE_ERROR)) {
    xEventGroupSetBits((EventGroupHandle_t)ctx, PIPELINE_BLOCK_BIT);
}
```

主任务就在这里等待：

```c
xEventGroupWaitBits(pipe_sync_evt,
                    PIPELINE_BLOCK_BIT,
                    pdTRUE,
                    pdFALSE,
                    portMAX_DELAY);
```

也就是说，这个 demo 播完一段内置音频后会自动退出 pipeline，并释放资源。

## 原厂音频配置

`board_peripherals.yaml` 里的音频输出：

```yaml
format: std-out
pins:
  mclk: -1
  bclk: 3
  ws: 4
  dout: 5
  din: 6
```

`board_devices.yaml` 里的 ES8389 DAC：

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

这和之前手写 I2S 测试最大的不同：

```text
原厂 GMF:
I2S STD TX, 不输出 MCLK, ES8389 slave, board manager 初始化 codec

之前手写:
尝试过 MCLK/TDM/手动寄存器初始化，没对齐原厂板级适配
```

后续自己写音频代码时，不建议从“猜 ES8389 寄存器”开始。更稳的路线是先复用 board manager 拿到 `esp_codec_dev_handle_t`，确认播放稳定后，再逐步替换 GMF 的输入源或 pipeline 元素。

## 可以怎么改

调音量：

```c
#define PLAYBACK_DEFAULT_VOLUME  80
```

改小一点：

```c
#define PLAYBACK_DEFAULT_VOLUME  50
```

替换 pipeline 元素：

```c
const char *name[] = {"aud_dec", "aud_bit_cvt", "aud_rate_cvt", "aud_ch_cvt"};
```

第一轮不建议乱删。后面如果确认输入音频格式和 codec 输出格式完全一致，才考虑减少转换元素。

替换输入源：

当前输入是：

```text
io_embed_flash
```

后续可以换成 SD 卡文件、HTTP 流、录音输入等。换输入源时，优先保持输出端 `io_codec_dev + board manager audio_dac` 不变，这样更容易定位问题。

## 调试时看什么

看 I2S 引脚：

```text
PERIPH_I2S: I2S[0] STD,  TX, ws: 4, bclk: 3, dout: 5, din: 6
```

看 codec 初始化：

```text
ES8389: Work in Slave mode
DEV_AUDIO_CODEC: Successfully initialized codec: audio_dac
```

看 codec 打开：

```text
Adev_Codec: Open codec device OK
```

看播放源：

```text
ESP_GMF_EMBED_FLASH: The read item is 1, embed://tone/1
```

看播放结束：

```text
ESP_GMF_EVENT_STATE_FINISHED
```

如果这些都有，但没有声音，再去量 ES8389 输出和 NS4150 输出；如果这些日志都没有，先不要量硬件，先查 board manager 和工程配置。
