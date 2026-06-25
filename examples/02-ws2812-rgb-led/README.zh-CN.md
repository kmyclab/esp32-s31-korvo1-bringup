# 02. 板载 RGB LED

这个 demo 用 RMT 驱动板载 WS2812 RGB LED，控制脚是 `GPIO37`。实测现象是红、绿、蓝、白、灭循环。

建议阅读顺序：

1. [bringup.md](bringup.md)：从命令行把 demo 跑起来。
2. [code_walkthrough.md](code_walkthrough.md)：跑通后再看代码结构和修改点。

对应源码：

```text
examples/02-ws2812-rgb-led/
```
