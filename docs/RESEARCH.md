# Research decisions

Checked 2026-11-28. These are upstream sources, not assumptions based on the
ESP32 Cardputer/ADV.

| Source | Consequence for UART |
| --- | --- |
| [M5Stack hardware/pin map](https://docs.m5stack.com/en/CardputerZero) | Linux CM0, 320×170 LCD, 46-key keyboard; EXT pin 12 RX and pin 14 TX; Grove shares GPIO14/15. |
| [Official peripheral guide](https://github.com/CardputerZero/Template/wiki/Peripheral-Development-Guide) | `/dev/ttyS0`; Grove UART mode is sysfs `grove_fun/brightness=0`. |
| [Official application template](https://github.com/CardputerZero/Template) | LVGL 9.5, fbdev/evdev device UI, ~700 ms hold-Esc convention, APPLaunch desktop/icon layout. UART uses a smaller standalone implementation. |
| [AppBuilder manifest schema](https://github.com/CardputerZero/AppBuilder/blob/main/docs/APP_BUILDER_JSON.md) | Package/store manifest; 320×170 screenshots, square icon, author, categories and seven permission flags. |
| [Packages publishing](https://github.com/CardputerZero/packages) | `.deb` distribution and store review; first release needs a video on real hardware. |
| [Raspberry Pi UART configuration](https://www.raspberrypi.com/documentation/computers/configuration.html#configuring-uarts) | 3.3 V logic, mini UART/PL011 distinctions and OS console/clock considerations. |
| [libvterm 0.3.3](https://github.com/neovim/libvterm/tree/v0.3.3) | Use an existing VT100/ANSI parser for shells instead of a new partial escape parser. |

The app uses the supported header TX/RX/GND and Grove routing. The exposed
connectors do not provide an ESP32-style arbitrary UART pin matrix. Choosing
a different tty does not reconfigure the kernel's device tree or move pins.

Publishing is a later action. The prepared listing points to the intended
`InnerFireZ/UART` repository and proposes share code `UART`. Repository
existence, title/code uniqueness and real-device behavior remain release gates.
