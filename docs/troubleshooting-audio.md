# Audio Troubleshooting

If the speaker is silent, check the path in this order.

## 1. PA_CTRL

```text
GPIO7 / PA_CTRL should be 3.3 V during playback.
```

NS4150 is disabled when PA_CTRL is low.

## 2. I2S Signals

For the verified 48 kHz stereo 16-bit STD I2S path:

```text
GPIO4 WS/LRCLK: about 48 kHz
GPIO3 BCLK:     about 1.536 MHz
GPIO5 DOUT:     changing audio data
GPIO2 MCLK:     no output in the verified path
```

## 3. ES8389 I2C

Scan the I2C bus:

```text
ES8389 should ACK at 7-bit address 0x10.
```

The schematic may show `0x20`; that is the 8-bit write address.

## 4. Known Pitfall

An earlier manual attempt used TDM, 4 slots, 16 kHz, and MCLK output. The board produced I2S clocks but ES8389 LOUT/ROUT had no audio waveform.

The working path is:

```text
I2S STD TX
MCLK disabled
ES8389 slave
PA_CTRL active high
```

Use `examples/05-es8389-i2s-playback` as the minimal reference.
