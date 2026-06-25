# 代码走读：I2S STD + ES8389 + PA_CTRL

先跑通 [bringup.md](bringup.md)，确认喇叭能出声，再看这篇。

这份 demo 的目标不是做播放器，而是把最小音频输出链路摸清楚：

```text
ESP32-S31 生成 PCM 测试音
    |
    v
I2S0 STD TX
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

## 文件

源码快照目录：

```text
i2s_audio_playback/
├── CMakeLists.txt
├── README.md
├── dependencies.lock
├── main/
│   ├── CMakeLists.txt
│   ├── idf_component.yml
│   └── i2s_audio_playback_main.c
└── sdkconfig
```

主逻辑只有一个文件：

```text
main/i2s_audio_playback_main.c
```

组件依赖在：

```text
main/idf_component.yml
```

内容是：

```yaml
dependencies:
  espressif/esp_codec_dev: "^1.3.6"
```

`esp_codec_dev` 负责封装 ES8389 的寄存器初始化、codec 打开、音量、静音和写 PCM 数据。

## 程序流程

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

数据流：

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

## 引脚定义

代码开头把硬件引脚集中定义：

```c
#define I2C_SDA_GPIO GPIO_NUM_0
#define I2C_SCL_GPIO GPIO_NUM_1

#define I2S_BCLK_GPIO GPIO_NUM_3
#define I2S_WS_GPIO GPIO_NUM_4
#define I2S_DOUT_GPIO GPIO_NUM_5

#define PA_CTRL_GPIO GPIO_NUM_7
```

注意这里没有再定义 `I2S_MCLK_GPIO GPIO_NUM_2`。这不是漏写，而是故意不让 ESP32-S31 输出 MCLK。

原因来自已经跑通的原厂 GMF board manager 配置：

```yaml
pins:
  mclk: -1
  bclk: 3
  ws: 4
  dout: 5
  din: 6

mclk_enabled: false
```

05 修复后的手写代码就是按这个方向收敛。

## 音频参数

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

含义：

| 参数 | 含义 |
| --- | --- |
| `SAMPLE_RATE_HZ` | 采样率，48 kHz |
| `TONE_HZ` | 测试音频率，1 kHz |
| `TONE_AMPLITUDE` | PCM 幅度，不用满量程，避免太刺耳 |
| `CHANNEL_COUNT` | 双声道，左、右各一份数据 |
| `CHANNEL_MASK` | `0x03` 表示左右声道都打开 |
| `TEST_VOLUME` | codec 输出音量 |
| `TONE_SECONDS` | 每次响 5 秒 |

48 kHz、16-bit、双声道对应的 BCLK 是：

```text
48000 * 16 * 2 = 1.536 MHz
```

## 初始化 I2S

函数：

```c
static esp_err_t init_i2s(void)
```

先创建 TX channel：

```c
i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_PORT, I2S_ROLE_MASTER);
chan_cfg.auto_clear = true;
i2s_new_channel(&chan_cfg, &s_tx_handle, NULL);
```

这里只要 TX，不需要 RX，所以第二个 handle 传 `NULL`。

然后配置 STD 模式：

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

这里有两个关键点。

第一，使用 `I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG`，也就是常见的标准 I2S 双声道格式。

第二，`.mclk = I2S_GPIO_UNUSED`。这和原厂 GMF 能出声的配置一致。

再补两个字段：

```c
std_cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_BOTH;
std_cfg.slot_cfg.ws_width = I2S_DATA_BIT_WIDTH_16BIT;
```

最后初始化并启动：

```c
i2s_channel_init_std_mode(s_tx_handle, &std_cfg);
i2s_channel_enable(s_tx_handle);
```

## 初始化 ES8389

函数：

```c
static esp_codec_dev_handle_t init_codec(void)
```

先创建 I2C bus：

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

ES8389 的控制接口走 I2C：

```c
audio_codec_i2c_cfg_t codec_i2c_cfg = {
    .port = I2C_PORT,
    .addr = ES8389_CODEC_DEFAULT_ADDR,
    .bus_handle = i2c_bus,
};
const audio_codec_ctrl_if_t *ctrl_if = audio_codec_new_i2c_ctrl(&codec_i2c_cfg);
```

`ES8389_CODEC_DEFAULT_ADDR` 是 `0x20`，这是 8-bit 写地址。换成常见 I2C 扫描里的 7-bit 地址就是 `0x10`。

音频数据接口走 I2S：

```c
audio_codec_i2s_cfg_t codec_i2s_cfg = {
    .port = I2S_PORT,
    .rx_handle = NULL,
    .tx_handle = s_tx_handle,
};
const audio_codec_data_if_t *data_if = audio_codec_new_i2s_data(&codec_i2s_cfg);
```

因为这个 demo 只播放，不录音，所以 `rx_handle = NULL`。

## ES8389 配置重点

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

几个容易踩坑的字段：

| 字段 | 本次取值 | 说明 |
| --- | --- | --- |
| `codec_mode` | `DAC` | 只播放，不采集 |
| `pa_pin` | GPIO7 | 控制 NS4150 `CTRL` |
| `pa_reverted` | `false` | 高电平使能功放 |
| `master_mode` | `false` | ES8389 做 I2S slave |
| `use_mclk` | `false` | 不使用 MCLK |

`pa_reverted = false` 很重要。NS4150 的 `CTRL` 原理图默认下拉到地，GPIO7 拉高后才使能功放。实测 PA_CTRL 为 3.3 V 时，功放处于使能状态。

`use_mclk = false` 也很重要。之前手写版本启用了 MCLK，并强行改 TDM 寄存器，结果 ES8389 没有模拟输出。GMF 跑通后确认，原厂适配不是这么配的。

## 打开 codec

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

这一步会让 `esp_codec_dev` 按采样率、位宽、声道数初始化 ES8389，并把输出取消静音。

应用层不需要手写 ES8389 寄存器。除非后面要调很细的模拟增益、输入通道或特殊格式，否则先让 `esp_codec_dev` 做默认初始化。

## 生成测试音

这份代码没有从文件读 WAV，也没有引入 MP3 解码。它直接在 RAM 里生成 PCM：

```c
static int16_t make_triangle_sample(size_t frame_index)
```

用的是三角波，不是正弦波：

```text
-12000 -> +12000 -> -12000
```

这么做的原因是简单、稳定、不需要 `sinf()`，也不需要额外处理 `libm` 链接。声音没有正弦波柔和，但很适合做硬件连通性测试。

填充双声道 buffer：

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

左右声道写同一份 sample，所以喇叭听到的是居中的单音。

## 写入音频数据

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

每次填 256 帧：

```text
256 frames * 2 channels * 16 bit = 1024 bytes
```

`esp_codec_dev_write()` 最终会把这些 PCM 数据送到 I2S TX。

主循环：

```c
while (1) {
    play_test_tone(codec);
    vTaskDelay(pdMS_TO_TICKS(2000));
}
```

所以实际现象是响 5 秒、停 2 秒，一直循环。

## 为什么原来的版本没声音

早期 05 尝试过：

```text
16 kHz
TDM
4 slot
GPIO2 输出 MCLK
手动写 ES8389 TDM / DSP-A / DSP-B 相关寄存器
```

示波器能看到 BCLK、LRCLK、DOUT 有变化，但 ES8389 的 LOUT/ROUT 没有模拟波形，NS4150 输入端也没有有效音频。

后来用原厂 GMF 验证：

- `06-gmf-es8389-playback` 可以播放内置音频。
- `07-gmf-a2dp-sink` 可以让手机通过蓝牙播放音乐。

这两个例程都说明硬件链路没问题。再看 GMF board manager 配置，关键差异是：

```text
format: std-out
mclk: -1
mclk_enabled: false
ES8389 slave mode
PA active_level: 1
```

所以 05 的修复方向不是继续调 TDM 寄存器，而是回到原厂已经验证的 STD I2S 输出方式。

## 后续怎么改

想调声音大小：

```c
#define TEST_VOLUME 65
```

想改测试音频率：

```c
#define TONE_HZ 1000
```

`TONE_HZ` 最好能整除 `SAMPLE_RATE_HZ`，例如 500、1000、2000。这样三角波周期是整数帧，波形更稳定。

想改成播放 WAV：

- 保留 `init_i2s()`。
- 保留 `init_codec()`。
- 把 `fill_1khz_stereo_tone()` 换成 WAV PCM 数据读取。
- 确保 WAV 的采样率、位宽、声道数和 `esp_codec_dev_open()` 一致，或者自己做重采样/声道转换。

想录音：

- 需要打开 RX channel。
- `codec_mode` 不能只用 DAC。
- I2S DIN GPIO6 要接入。
- ES8389 ADC 也要打开。

录音不是这份 demo 的目标，建议单独开新目录测试。
