# 07. GMF A2DP Sink 蓝牙音箱

这个测试把 ESP32-S31-Korvo-1 做成一个蓝牙音箱：手机通过经典蓝牙 A2DP 连接开发板，手机播放音乐，开发板从板载 ES8389 + NS4150 + 喇叭输出声音。

实测结果：手机可以连接 `ESP32S31_A2DP`，连接后可以正常播放音乐。

建议阅读顺序：

1. [bringup.md](bringup.md)：从新目录拉 GMF、配置 A2DP Sink、编译、烧录、手机连接播放。
2. [code_walkthrough.md](code_walkthrough.md)：跑通后再看蓝牙 stream、GMF pipeline、ES8389 输出链路。

本次验证工作目录：

```text
gmf-work/07-gmf-a2dp-sink/
```

原厂例程位置：

```text
07-gmf-a2dp-sink/esp-gmf/packages/esp_bt_audio/examples/bt_audio/
```

笔记目录里的源码快照：

```text
examples/07-gmf-a2dp-sink/
```

注意：笔记里的 `bt_audio` 是轻量源码快照，方便读代码。这个 GMF 例程依赖完整 `esp-gmf` 仓库里的组件，真正编译请进入上面的原厂例程目录。
