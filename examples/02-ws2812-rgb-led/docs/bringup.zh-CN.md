# 跑起来：板载 RGB LED

这个步骤只关心一件事：把 `rgb_led` 烧进去，看到板载灯按红、绿、蓝、白、灭循环。

## 硬件

不用外接模块。开发板上自带一颗 WS2812 RGB LED。

原理图里的连接关系：

```text
WS2812_CTRL -> GPIO37
```

## 已验证环境

```text
Board:      ESP32-S31-Korvo-1
Port:       /dev/ttyUSB0
ESP-IDF:    v6.1-dev-5769-gfb14a3e7f45
IDF_PATH:   $IDF_PATH
Target:     esp32s31
```

`esp32s31` 目前在这份 ESP-IDF 里还是 preview target，命令里要带 `--preview`。

## 进入工程

工作区里的工程：

```bash
cd examples/02-ws2812-rgb-led
```

笔记里归档的工程：

```bash
cd examples/02-ws2812-rgb-led
```

## 加载 IDF 环境

```bash
source /path/to/esp-idf/export.sh
idf.py --version
```

预期版本：

```text
ESP-IDF v6.1-dev-5769-gfb14a3e7f45
```

## 编译

```bash
idf.py --preview set-target esp32s31
idf.py --preview build
```

编译成功后会生成：

```text
build/rgb_led.bin
```

本次记录的大小：

```text
rgb_led.bin binary size 0x2e850 bytes.
Smallest app partition is 0x100000 bytes.
0xd17b0 bytes (82%) free.
```

## 烧录和查看日志

```bash
idf.py --preview -p /dev/ttyUSB0 flash monitor
```

退出 monitor：

```text
Ctrl + ]
```

## 正常现象

板载 RGB LED 循环显示：

```text
red -> green -> blue -> white -> off
```

串口日志里会看到：

```text
Project name:     rgb_led
rgb_led: ESP32-S31-Korvo-1 RGB LED test
rgb_led: Board WS2812 control pin: GPIO37
rgb_led: Set LED color: red (R=32, G=0, B=0)
rgb_led: Set LED color: green (R=0, G=32, B=0)
rgb_led: Set LED color: blue (R=0, G=0, B=32)
rgb_led: Set LED color: white (R=32, G=32, B=32)
rgb_led: Set LED color: off (R=0, G=0, B=0)
```

## 常见问题

串口不对：

```bash
ls -l /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```

忘了 preview：

```bash
idf.py --preview build
```

灯不亮：

- 确认烧录的是 `02-ws2812-rgb-led`，不是 `hello_world`。
- 确认日志里能看到颜色循环。
- 确认代码里使用的是 `GPIO37`。

flash size 警告：

```text
Detected size(16384k) larger than the size in the binary image header(2048k).
```

这个 demo 不受影响。后面做文件系统、图片、音频资源时再把 flash size 改成 16MB。
