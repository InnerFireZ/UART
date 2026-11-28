# Hardware and permissions

Verify the board revision and connector orientation against the
[M5Stack Cardputer Zero pin map](https://docs.m5stack.com/en/CardputerZero).
Use 3.3 V TTL logic, common ground and crossed TX/RX. The CM0 UART pins are
not 5 V tolerant; RS-232 voltage levels require a transceiver. Leave the
connector's power pins disconnected when the target has its own supply.

For the top header, use the **printed labels first**: **G14** is Cardputer TX,
**G15** is Cardputer RX, and **GND** is ground. The physical pin numbers below
are additional identifiers. The app's idle screen and pin guide show these
same labels.

| Connection | Cardputer Zero | Target |
| --- | --- | --- |
| Header TX | Pin 14 / GPIO14 | RX |
| Header RX | Pin 12 / GPIO15 | TX |
| Header ground | Pin 4 | GND |
| Grove yellow | GPIO14 TX in UART mode | RX |
| Grove white | GPIO15 RX in UART mode | TX |
| Grove black | GND | GND |
| Header power | Pin 6 / 5VOUT | Optional 5V supply only |
| Header input | Pin 2 / 5VIN | Not a UART connection; leave disconnected |
| Grove red | 5 V supply, not serial logic | Optional 5V supply only |

Grove and the header share GPIO14/15. Connect one target at a time: two
target TX outputs on the shared RX line can contend. Other exposed pins are
GPIO, SPI, I2C or switched USB, not extra freely assignable UART channels.
The internal Bluetooth UART is not a user debug connector.

## Device nodes and formats

The official peripheral guide uses `/dev/ttyS0`; `/dev/serial0` may be a
symlink to the active primary port on other images. Use Setup → Serial device
to choose a detected port or enter a path. USB adapters appear as `/dev/ttyUSB*`
or `/dev/ttyACM*`. Choose USB/custom mode for those adapters or a test PTY.

On Raspberry Pi, `/dev/ttyS0` is normally the mini UART. It cannot provide
parity, has limited framing capabilities and depends on a stable core clock.
Start with **115200 8N1, no flow control**. All format choices are available
for capable USB adapters/PL011 drivers; unsupported formats must not be
assumed to work just because a kernel accepts a configuration. UART verifies
the driver's reported speed/framing and reports rejected combinations.
See [Raspberry Pi UART documentation](https://www.raspberrypi.com/documentation/computers/configuration.html#configuring-uarts).

Check the device's own UART overlay and clock setup before high-speed use.
If necessary, use the OS's serial configuration to enable the UART and disable
its login console. This application does not edit `/boot`, stop getty/Bluetooth,
claim arbitrary GPIOs or kill programs holding the port.

## Permissions

The app runs as the launcher user. That user needs read/write access to the
selected tty, input event device and built-in framebuffer. Diagnose first:

```sh
id
ls -l /dev/ttyS0 /dev/serial0 /dev/fb0 /dev/input/by-path/
cat /sys/class/leds/grove_fun/brightness
```

For a conventional group-based image, an administrator can add the app user
to `dialout`, `input` and `video`, then log out and back in. Do not make UART
setuid or run the entire GUI as root solely to access a tty. Actual groups
vary by OS image; check the paths above before changing permissions.

Selecting Grove causes UART to read `grove_fun/brightness` and set it to `0`
if it is in I2C mode, restoring its previous value on disconnect/clean exit.
If the launcher user cannot write it, switch Grove to UART using the device's
Settings app, or configure it once as an administrator:

```sh
echo 0 | sudo tee /sys/class/leds/grove_fun/brightness
```

The **6 Power** page reads `ext_5v_out/brightness` (top header 5VOUT) and
`grove_5v_out/brightness`. It asks for **6 Enable** before switching either
output on. Off is immediate. Outputs switched on by the app are switched off
on clean exit; an output already on is left alone unless operated here.
No output is enabled automatically when connecting, changing baud or starting
the app. The two switches need write access, normally through the GPIO group.

These are separate power supplies, not selectable UART signal voltages.
G14/G15 remain 3.3 V TTL. Never connect a 5 V supply to either signal pad.
The app does not measure the target voltage. Check the target supply rating
and avoid backfeeding a target that is already powered.

The app never changes USB/GPIO mux rails. An already-UART Grove needs only read
permission on its mode file. A force kill or power loss cannot run cleanup;
check power outputs and Grove mode after such an exit.

## RX-only and shell use

RX-only blocks application writes, automatic terminal replies, BREAK and
modem control. For physically passive monitoring connect **only target TX
to Cardputer RX and GND**; opening a UART does not disconnect its TX driver.
USB adapters may assert modem lines when opened according to their drivers.

RTS/CTS, DTR and RTS are not wired to the native header UART pins. They are
offered only in USB/custom mode, and ioctl errors are displayed if unsupported.
No hardware baud measurement or automatic pin probing is implemented.
