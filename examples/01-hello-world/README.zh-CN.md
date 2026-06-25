# 01. Hello World

这是 ESP32-S31-Korvo-1 的第一个 ESP-IDF 环境验证案例。

它验证：

- ESP-IDF 环境
- `esp32s31` preview target
- 串口烧录
- monitor 日志输出

## 编译和烧录

```bash
source /path/to/esp-idf/export.sh
idf.py --preview set-target esp32s31
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

串口按实际情况替换。

## 正常现象

串口会打印 ESP-IDF hello world 日志和重启倒计时。

## 说明

如果这个案例不能编译或烧录，先修好 ESP-IDF 环境，再继续调板级外设。
