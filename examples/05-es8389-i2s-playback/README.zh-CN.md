# 05. 手写 I2S 播放 ES8389 测试音

这个测试不用 GMF，不走 board manager，直接在普通 ESP-IDF 工程里初始化 I2S、ES8389 和 PA_CTRL，然后让板载喇叭播放 1 kHz 测试音。

实测结果：烧录后可以听到周期性的“嘟嘟嘟”声音。

建议阅读顺序：

1. [bringup.md](bringup.md)：从源码快照开始编译、烧录、确认喇叭出声。
2. [code_walkthrough.md](code_walkthrough.md)：跑通后再看 I2S STD、ES8389、PA_CTRL 和测试音生成逻辑。

本次验证工作目录：

```text
examples/05-es8389-i2s-playback/
```

笔记目录里的源码快照：

```text
examples/05-es8389-i2s-playback/
```

这份 05 的修复是基于 06/07 两个已经跑通的 GMF 结果反推出来的。关键点很简单：

- I2S 使用 `STD TX`，不是 TDM。
- ESP32-S31 不输出 MCLK，`mclk = I2S_GPIO_UNUSED`。
- ES8389 工作在 slave mode，`use_mclk = false`。
- 功放 NS4150 的 `CTRL` 接 GPIO7，高电平使能。

之前 05 没声音，不是硬件链路坏了。06 的 GMF 内置音频、07 的 A2DP Sink 都已经证明 ES8389、NS4150、喇叭和电源链路是好的。问题主要在手写初始化时走错了音频格式和 MCLK 配置。
