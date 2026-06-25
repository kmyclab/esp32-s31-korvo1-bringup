# 05. Manual I2S Playback With ES8389

This test does not use GMF or board manager. It is a plain ESP-IDF project that initializes I2S, ES8389, and PA_CTRL directly, then plays a 1 kHz test tone through the onboard speaker.

Verified result: after flashing, the board plays a repeating beep tone.

Recommended reading order:

1. [bringup.md](bringup.md): build, flash, and confirm that the speaker produces sound.
2. [code_walkthrough.md](code_walkthrough.md): after it works, read through the I2S STD, ES8389, PA_CTRL, and tone generation code.

Verified working directory:

```text
examples/05-es8389-i2s-playback/
```

Source snapshot in this notes directory:

```text
examples/05-es8389-i2s-playback/
```

This fixed version was derived from the GMF tests that already worked in 06 and 07. The important points are:

- Use `I2S STD TX`, not TDM.
- Do not output MCLK from ESP32-S31: `mclk = I2S_GPIO_UNUSED`.
- Run ES8389 in slave mode: `use_mclk = false`.
- NS4150 `CTRL` is wired to GPIO7 and is active high.

The earlier 05 build was silent because the software initialization path was wrong, not because the board was broken. The GMF embedded-audio test and the A2DP Sink test both proved that ES8389, NS4150, the speaker, and the power path are good.
