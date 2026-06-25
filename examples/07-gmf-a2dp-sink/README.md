# 07. GMF A2DP Sink Bluetooth Speaker

This test turns the ESP32-S31-Korvo-1 into a Bluetooth speaker. A phone connects to the board over Classic Bluetooth A2DP, plays music, and the board outputs audio through the onboard ES8389 + NS4150 + speaker path.

Verified result: the phone can connect to `ESP32S31_A2DP` and play music normally.

Suggested reading order:

1. [bringup.md](bringup.md): create the GMF workspace, configure A2DP Sink, build, flash, connect from a phone, and play music.
2. [code_walkthrough.md](code_walkthrough.md): after it works, read how the Bluetooth stream, GMF pipeline, and ES8389 output path fit together.

Verified workspace:

```text
gmf-work/07-gmf-a2dp-sink/
```

Factory example path:

```text
07-gmf-a2dp-sink/esp-gmf/packages/esp_bt_audio/examples/bt_audio/
```

Source snapshot in this note:

```text
examples/07-gmf-a2dp-sink/
```

Note: this `examples/07-gmf-a2dp-sink` directory is a lightweight source snapshot for reading. This GMF example depends on components from the full `esp-gmf` repository, so build from the factory example path above.
