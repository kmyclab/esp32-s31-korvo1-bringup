# 04. I2C 设备扫描

这个例程扫描 ESP32-S31-Korvo-1 上 ES8389 codec 所在的 I2C 总线。

## 硬件

```text
GPIO0 -> I2C SDA
GPIO1 -> I2C SCL
```

ES8389 预期地址：

```text
7-bit 地址:      0x10
8-bit write 地址: 0x20
```

## 编译和烧录

```bash
source /path/to/esp-idf/export.sh
idf.py --preview set-target esp32s31
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

## 正常现象

串口每 5 秒打印一次 I2C 扫描表。ES8389 应该在 7-bit 地址 `0x10` 应答。

也可能看到 `0x14` 附近的其他板载 I2C 设备。非 codec 地址需要结合原理图确认，不要直接猜。

## 为什么要先做这个

调 I2S 或 codec 播放前，应该先确认 ES8389 在 I2C 上可见。如果 codec 不应答，音频播放初始化就不可靠。
