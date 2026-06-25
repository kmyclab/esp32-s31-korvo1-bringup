# 06. GMF 原厂链路验证 ES8389 音频播放

这个测试用乐鑫 `esp-gmf` 里的 `pipeline_play_embed_music` 例程验证板载 ES8389 + NS4150 扬声器链路。

这次不是继续手写 I2S 初始化，而是走原厂 `board manager`。实测结果：烧录后喇叭可以正常播放内置音频。

建议阅读顺序：

1. [bringup.md](bringup.md)：从零开始拉 GMF、选择板型、编译、烧录、听到声音。
2. [code_walkthrough.md](code_walkthrough.md)：跑通后再看 GMF pipeline、board manager 和 ES8389 初始化链路。

本次验证工作目录：

```text
gmf-work/06-gmf-es8389-playback/
```

原厂例程位置：

```text
06-gmf-es8389-playback/esp-gmf/gmf_examples/basic_examples/pipeline_play_embed_music/
```

笔记目录里的源码快照：

```text
examples/06-gmf-es8389-playback/
```

注意：笔记里的 `pipeline_play_embed_music` 是轻量源码快照，方便读代码。GMF 例程依赖整个 `esp-gmf` 仓库里的组件，真正编译请进入上面的原厂例程目录。
