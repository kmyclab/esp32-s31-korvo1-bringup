# Audio System

The board audio output path is:

```text
ESP32-S31
    |
    | I2S STD TX
    | BCLK GPIO3
    | WS   GPIO4
    | DOUT GPIO5
    v
ES8389 DAC
    |
    v
NS4150 amplifier
    |
    v
Speaker
```

Control bus:

```text
I2C SDA GPIO0
I2C SCL GPIO1
```

Power amplifier control:

```text
GPIO7 -> PA_CTRL
High  -> amplifier enabled
Low   -> amplifier disabled
```

ES8389 address:

```text
7-bit I2C address:   0x10
8-bit write address: 0x20
```

Verified playback configuration:

```text
I2S mode:    STD TX
Sample rate: 48 kHz
Data width:  16-bit
Channels:    stereo
MCLK:        disabled
ES8389:      slave mode
PA_CTRL:     active high
```

The manual I2S example intentionally disables MCLK. This follows the working GMF board manager path for this board.
