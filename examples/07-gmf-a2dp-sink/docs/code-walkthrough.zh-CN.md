# 代码走读：GMF A2DP Sink

先跑通 [bringup.md](bringup.md)，确认手机连接 `ESP32S31_A2DP` 后能播放音乐，再看这篇。

这份例程比第 06 篇复杂。第 06 篇是“从 flash 读内置音频再播放”，这次是“蓝牙收到手机推过来的音频流，再交给 GMF pipeline 解码和输出”。

## 文件

原厂例程位置：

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

本次主要看这几个文件：

```text
main/main.c          蓝牙 host、board manager、事件回调、命令行
main/pool_reg.c      注册 GMF 元素和 IO
main/stream_proc.c   蓝牙 stream 到 GMF pipeline 的绑定和状态切换
main/codec_defs.h    codec 输出采样率、声道等定义
```

## 数据怎么走

```text
手机音乐 App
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
aud_dec          SBC/LC3 解码，A2DP 常见是 SBC
    |
    v
aud_asrc         采样率/声道适配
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

这条链路在代码里叫 `bt2codec` pipeline。

## 程序启动流程

```text
app_main()
    |
    +-- nvs_flash_init()
    |
    +-- esp_board_manager_init()
    |       |
    |       +-- 初始化 I2C/I2S/GPIO/ADC 等外设
    |       +-- 初始化 audio_dac: ES8389 DAC + PA_CTRL
    |       `-- 初始化 audio_adc: ES8389 ADC
    |
    +-- 打开 audio_dac / audio_adc
    |
    +-- esp_gmf_pool_init()
    |
    +-- pool_reg()
    |       |
    |       +-- 注册 aud_dec / aud_enc
    |       +-- 注册 aud_rate_cvt / aud_ch_cvt / aud_bit_cvt / aud_asrc
    |       +-- 注册 io_codec_dev
    |       `-- 注册 io_bt
    |
    +-- stream_proc_init()
    |       |
    |       +-- 创建 bt2codec pipeline
    |       +-- 创建 codec2bt pipeline
    |       `-- 创建 local2bt pipeline
    |
    +-- 初始化 Classic BT controller
    |
    +-- 配置 Bluedroid host，设备名 ESP32S31_A2DP
    |
    +-- esp_bt_audio_init()
    |
    +-- esp_bt_audio_classic_set_scan_mode(true, true)
    |
    `-- cli_init()
```

本轮只测 A2DP Sink，所以真正用到的是：

```text
手机 -> bt2codec pipeline -> ES8389 DAC
```

`codec2bt` 和 `local2bt` 是这个通用例程保留给 HFP / A2DP Source 等场景的。

## 蓝牙名

本次为了方便手机搜索，固定了蓝牙名：

```c
#define BT_UI_DEVICE_NAME             "ESP32S31_A2DP"
```

在 Bluedroid host 初始化时写入：

```c
esp_bt_audio_host_bluedroid_cfg_t host_cfg = ESP_BT_AUDIO_HOST_BLUEDROID_CFG_DEFAULT();
snprintf(host_cfg.dev_name, sizeof(host_cfg.dev_name), "%s", BT_UI_DEVICE_NAME);
ESP_LOGI(TAG, "Bluetooth device name: %s", host_cfg.dev_name);
host_config = &host_cfg;
```

所以启动日志里能看到：

```text
BT_AUD_EXAMPLE: Bluetooth device name: ESP32S31_A2DP
```

手机端就搜索这个名字。

## A2DP Sink 角色

角色选择在 `main/Kconfig.projbuild`：

```text
GMF_EXAMPLE_A2DP_SINK
GMF_EXAMPLE_A2DP_SOURCE
```

本次配置文件里选择的是：

```text
CONFIG_GMF_EXAMPLE_A2DP_SINK=y
# CONFIG_GMF_EXAMPLE_A2DP_SOURCE is not set
```

`main.c` 里根据配置生成 Classic BT roles：

```c
#ifdef CONFIG_GMF_EXAMPLE_A2DP_SINK
    roles |= ESP_BT_AUDIO_CLASSIC_ROLE_A2DP_SNK;
#endif
```

最后交给 `esp_bt_audio_init()`：

```c
esp_bt_audio_config_t bt_config = {
    .host_config = host_config,
    .event_cb = bt_audio_event_cb,
    .event_user_ctx = NULL,
    .classic.roles = get_classic_roles(),
};

ESP_ERROR_CHECK(esp_bt_audio_init(&bt_config));
```

初始化完成后设置为可连接、可发现：

```c
ESP_ERROR_CHECK(esp_bt_audio_classic_set_scan_mode(true, true));
```

这就是手机能搜到 `ESP32S31_A2DP` 的原因。

## GMF pool 注册了什么

`pool_reg.c` 负责把后面可能用到的 GMF 元素和 IO 注册到 pool。

音频元素：

```text
aud_dec       音频解码
aud_enc       音频编码
aud_rate_cvt  采样率转换
aud_ch_cvt    声道转换
aud_bit_cvt   位宽转换
aud_aec       回声消除，通话场景用
aud_asrc      异步采样率转换
```

IO：

```text
io_codec_dev  读写 ES8389
io_file       文件输入/输出
io_bt         蓝牙 stream 输入/输出
```

对 A2DP Sink 来说，最关键的是：

```text
io_bt(reader) -> aud_dec -> aud_asrc -> io_codec_dev(writer)
```

## Stream 状态机

蓝牙连接建立后，并不是马上有音频数据。只有手机开始推流，`esp_bt_audio` 才会创建 stream，并通过事件回调通知应用。

事件入口在 `main.c`：

```c
case ESP_BT_AUDIO_EVENT_STREAM_STATE_CHG: {
    esp_bt_audio_event_stream_st_t *stream_state = event_data;
    stream_proc_state_chg(stream_state->stream_handle, stream_state->state);
    break;
}
```

真正处理在 `stream_proc.c`：

```c
void stream_proc_state_chg(esp_bt_audio_stream_handle_t stream,
                           esp_bt_audio_stream_state_t state)
```

状态流转可以理解为：

```text
ALLOCATED
    |
    +-- stream_proc_prepare()
    |       |
    |       +-- 判断 stream 方向
    |       +-- A2DP Sink: 选择 bt2codec_pipe
    |       +-- 把 Bluetooth stream 绑定到 io_bt
    |       +-- 根据 codec_info 配置解码器
    |       `-- 配置 ASRC 输出到 ES8389 需要的格式
    |
STARTED
    |
    +-- stream_proc_post_pipeline_action(... RUN)
    |
STOPPED
    |
    +-- 停止并 reset pipeline
    |
RELEASED
    |
    `-- 释放 stream 相关资源
```

## bt2codec pipeline

当 stream 方向是 Sink，也就是“蓝牙数据流入本机”时：

```c
if (dir == ESP_BT_AUDIO_STREAM_DIR_SINK) {
    ESP_LOGI(TAG, "Prepare bt to codec pipeline");
    user_d->pipe = bt2codec_pipe;
    esp_gmf_io_bt_set_stream(ESP_GMF_PIPELINE_GET_IN_INSTANCE(user_d->pipe), stream);
    ...
}
```

这里的 `ESP_BT_AUDIO_STREAM_DIR_SINK` 容易误解。它是从蓝牙角色角度说的：本机是 sink，接收手机发来的音频。

接着根据手机协商出来的 codec 信息配置解码器：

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

经典蓝牙 A2DP 常见是 SBC。这里例程写得更通用，也兼容 LC3 相关路径。

然后配置 ASRC，把蓝牙音频格式适配到 DAC 输出格式：

```c
stream_proc_set_asrc_dest(user_d->pipe,
                          0,
                          CODEC_DAC_SAMPLE_RATE,
                          __builtin_popcount(codec_info.channels),
                          CODEC_DAC_CHANNELS,
                          bt2codec_asrc_weight,
                          STREAM_PROC_ASRC_MAX_WEIGHT_LEN);
```

最后启动 pipeline：

```c
stream_proc_post_pipeline_action(user_d->pipe, STREAM_PROC_PIPELINE_RUN);
```

## ES8389 输出

ES8389 不是在蓝牙代码里手写寄存器初始化的，而是继续走 board manager：

```c
ESP_ERROR_CHECK(esp_board_manager_init());
```

启动日志里能看到它沿用了第 06 篇验证过的配置：

```text
PERIPH_I2S: I2S[0] STD,  TX, ws: 4, bclk: 3, dout: 5, din: 6
ES8389: Work in Slave mode
DEV_AUDIO_CODEC: Successfully initialized codec: audio_dac
Adev_Codec: Open codec device OK
```

这也是本次能快速跑通的关键：蓝牙输入是新的，但 codec 输出仍然复用原厂 board manager 已验证链路。

## 为什么关闭 UI

原厂 S31 classic 默认配置会打开 LVGL UI，并涉及 LCD、Touch 等板级设备。

本轮目标只是验证：

```text
手机 A2DP -> 开发板喇叭
```

屏幕 UI 不是必要条件。为了减少变量，本次新增：

```text
sdkconfig.defaults.esp32s31.a2dp_sink
```

并关闭：

```text
# CONFIG_EXAMPLE_BT_UI_ENABLE is not set
```

这样手机端直接通过系统蓝牙连接，不依赖开发板屏幕显示。

## 调试时看什么

先看蓝牙名：

```text
BT_AUD_EXAMPLE: Bluetooth device name: ESP32S31_A2DP
```

再看 A2DP Sink：

```text
BT_AUD_A2D_SINK: A2DP sink: initialized
BT_AUD_HOST: Setting bluedroid scan mode: connectable true, discoverable true
```

看 ES8389：

```text
DEV_AUDIO_CODEC: Successfully initialized codec: audio_dac
Adev_Codec: Open codec device OK
```

手机开始播放后，看 stream：

```text
Stream state changed
Prepare bt to codec pipeline
Codec Info
```

如果手机连接成功但没声音，按顺序查：

```text
手机媒体输出设备
手机音量
A2DP stream 状态
bt2codec pipeline 状态
ES8389 audio_dac 是否打开
PA_CTRL / 喇叭链路
```

不要一上来就怀疑硬件。第 06 篇和本篇都已经证明 ES8389 + NS4150 链路可以工作。

## 可以怎么改

改蓝牙名：

```c
#define BT_UI_DEVICE_NAME             "ESP32S31_A2DP"
```

改成自己想要的名字后重新编译烧录。

调整音量：

这个例程支持 AVRCP 音量事件，手机侧调音量会通过事件回调进来：

```c
case ESP_BT_AUDIO_EVENT_VOL_ABSOLUTE:
case ESP_BT_AUDIO_EVENT_VOL_RELATIVE:
```

代码里最终会调用：

```c
esp_codec_dev_set_out_vol(codec_handle->codec_dev, cmd.vol);
```

如果后续要加实体按键调音量，可以复用这个 volume control 任务。

保留输出链路，替换输入源：

后面如果测试 SD 卡播放、HTTP 播放、录音回放，建议继续保留：

```text
board manager audio_dac -> esp_codec_dev -> ES8389 -> NS4150
```

先只替换输入侧。这样定位问题会简单很多。
