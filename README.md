# UART

A keyboard-driven serial console for **M5Stack Cardputer Zero**, with a native
320×170 LVGL interface. Black background, neon-red chrome, white terminal text
by default. Author: [InnerFireZ](https://github.com/InnerFireZ).

Version **0.2.9** fixes keyboard transmission in LOG view, supports the
Cardputer Zero Sym layer and Fn navigation/function keys, and gives the
connected console its Ctrl and Alt shortcuts while typing. Tap Esc to reach
UART controls and scrollback.

Version **0.2.8** adds **F/Up** and **X/Down** line scrolling in text, hex and
LOG while in terminal controls. The header marks history mode; incoming data
keeps arriving without moving the lines being read. Hold F/Up to jump to the
oldest saved line; hold X/Down to return to live output. Shell typing keeps native
arrows and F/X as target input. Alt+Up/Down scroll by a screen in controls.
Version 0.2.7 adds a selectable **LOG packet view** for this target's
framed debug stream. In terminal controls, press **V** to cycle text, hex and
LOG, or change Setup > Receive view. Binary records are hidden in LOG view;
raw captures retain every byte. This decoder is for the `7E` LOG framing
described in [hardware notes](docs/HARDWARE.md), not arbitrary binary protocols.
Version 0.2.6 automatically powers the top CAP UART buffer on startup and
when linking that connection. This also energizes **5VOUT pin 6**; leave it
unconnected when monitoring a separately powered target. App-enabled power
turns off on clean exit. USB/custom and Grove connections do not auto-enable it.
Version 0.2.5 keeps the terminal visible in RX-only mode, including before
the first received byte. Enter returns to live RX without a blocking notice.
Version 0.2.4 uses the store-compliant `cardputer-uart` executable name.
Version 0.2.3 cleans up the screens after independent interface QA, adds a
scrolling editor with a visible cursor and recoverable validation, and fixes
disconnect state and minimum-baud navigation. F/X/Z/C navigate every quick page.
The 0.2.0 update added the 4–8 action row below the display, separate control
and typing modes, live baud adjustment and confirmed 5V output switches.

![Actual simulator capture using sample serial data](screenshots/terminal.png)

This is the Linux Cardputer Zero app, built for APPLaunch. It is not firmware
for the ESP32 Cardputer or Cardputer ADV.

## Features

- GPIO14 TX / GPIO15 RX via the 14-pin header or switchable Grove connector.
  These are the same UART signals, not two independent channels.
- The default connection is the **top CAP header**, labelled **G14**, **G15**
  and **GND** on the device. Tools > Pins shows the crossed-wire guide.
- USB serial adapters (`ttyUSB*`, `ttyACM*`) and an editable serial device path.
- Common baud presets plus numeric rates from 50 to 4,000,000; 5–8 data bits;
  none/even/odd/mark/space parity; 1/2 stop bits; none/XON-XOFF/RTS-CTS flow.
  Hardware and drivers determine which combinations actually work. The native
  mini UART has fewer capabilities; see [hardware notes](docs/HARDWARE.md).
- VT100/ANSI terminal emulation, cursor movement, erase sequences, alternate
  screen, shell control keys and application-mode arrows via libvterm.
- Immediate keystroke transmission for shells, separate text and hex composers,
  CR/LF/CRLF/no Enter ending, BS/DEL backspace and optional local echo.
- RX-only mode blocks application TX, BREAK and modem-line changes.
  Software flow control is disabled in this mode to prevent automatic XON/XOFF TX.
- Hex + ASCII receive view, 1,000 lines of scrollback and raw RX capture files.
- LOG view extracts printable messages from supported binary LOG packets,
  including packets split across reads. Switch views without disconnecting.
- 10/12 px monospace fonts; six color presets or any visible `RRGGBB` color.
  Target ANSI colors can be honored or overridden by the chosen text color.
- 250 ms BREAK and USB-adapter DTR/RTS controls when supported.
- Dedicated baud page, including live changes when no TX/BREAK is in progress.
- Power page for **CAP I/O + 5VOUT (pin 6)** and Grove red-wire 5V. CAP power
  enables the header UART buffer automatically for the top-header connection;
  manual enabling asks for confirmation. App-enabled power turns off on clean exit.
  UART logic voltage remains **3.3V TTL** and is not adjustable in software.
- Settings saved per user, exclusive tty access, serial-state restoration,
  clean 700 ms hold-Esc exit and SIGINT/SIGTERM handling.

## Install on Cardputer Zero

Copy `dist/cardputer-uart_0.2.8_arm64.deb` to the device, then run:

```sh
sudo apt install ./cardputer-uart_0.2.8_arm64.deb
```

Reopen APPLaunch (restart its service if your image does not refresh the list)
and choose **UART**. Press **5 Baud** to choose the target speed and **4 Link**
to open the port. Press **Enter** to type to the target. If access fails,
follow [hardware and permissions](docs/HARDWARE.md).
The application does not request sudo or install a background service.

## Controls

The five chips line up with keyboard keys **4, 5, 6, 7, 8** directly below the
display. UART starts in **controls mode**. Received data continues to display
while changing options.

| Page | 4 | 5 | 6 | 7 | 8 |
| --- | --- | --- | --- | --- | --- |
| Terminal controls | Link / unlink | Baud | Power | Tools | Menu |
| Baud | Back | Slower | Faster | Custom baud | Menu |
| Power | Header 5V | Grove 5V | Voltage / pin info | Back | Menu |
| Tools | Send text | Send hex | Start / stop capture | Printed pin guide | Menu |
| Menu | Back | Previous option | Next option | Edit / activate | Done |
| Power confirmation | Cancel | — | Enable | — | Cancel |

**With RX-only off, Enter switches the terminal to typing mode.** Numbers 4–8, Tab completion and
shell keys then go to the target. A short **Esc returns to controls**, without
sending a byte. Use **Ctrl+[** to send an ESC byte to the target. In an editor,
all digits and F/X/Z/C type normally; native arrows, Home/End and Delete edit
at the cursor. Enter applies or sends; invalid input stays available to correct.
Esc cancels. Hold Esc exits from
either mode or any popup.

**RX-only keeps the terminal in MONITOR mode.** Received data stays visible;
Enter returns to live output without sending anything. Keys 4–8 still operate
the local controls. The terminal stays available before data arrives, and the
wiring guide is accessed separately through Tools > Pins or Ctrl+P.

The existing shortcuts remain available:

In menus, **F = Up, X = Down, Z = Left, C = Right**, matching the arrows
printed on the Cardputer keys. Uppercase letters work too. On Power, Tools,
Pins and Help, F/Z select the previous action, X/C the next; **Enter activates
the highlighted action**. Arrow presses only move focus, including on Power;
enabling still requires **6 Enable** in its confirmation notice. On Baud,
F/C increase speed and X/Z decrease it; Enter or 7 edits a custom rate.
F/X scroll notices. While typing to the target
or editing a field, these letters remain ordinary text. Ctrl/Alt combinations
keep their existing behavior.

| Key | Action |
| --- | --- |
| Hold Esc for 700 ms | Exit from every page, editor or notice; close UART and save capture |
| Tap Esc | Leave typing, close overlay, or return to terminal controls |
| Ctrl+[ in typing mode | Send one ESC byte to the target |
| Ctrl+O | Connect / disconnect |
| Ctrl+] | Setup / return to terminal |
| Fn+H, or F1 / Ctrl+H in controls | Help |
| Ctrl+P | Wiring guide |
| Ctrl+X | Compose text, then Enter to send with configured ending |
| Ctrl+Y | Compose hex byte pairs, then Enter to send exactly those bytes |
| Ctrl+G | Start / stop raw RX capture |
| V in terminal controls | Cycle text, hex and LOG receive views; ordinary V while typing |
| F / Up, X / Down in terminal controls | Scroll the selected view up/down one line; header shows HISTORY |
| Hold F / Up, X / Down in terminal controls for 700 ms | Jump to the top / bottom of saved history |
| Ctrl+L | Clear all receive views, scrollback and partial LOG packet |
| Page Up / Page Down or Alt+Up / Alt+Down in controls | Scroll history by one screen |
| Home / End in controls | Jump to oldest saved line / live output |
| Setup: F / X or Up / Down | Select option |
| Setup: Z / C or Left / Right | Change option or cycle detected devices / baud / colors |
| Setup: Enter or 7 | Edit device, custom baud or custom color; activate other options |
| Editor: Ctrl+U | Clear field |
| Notice: F / X or Up / Down | Scroll long message |

In typing mode, use **Fn+F/X/Z/C** for Up/Down/Left/Right,
**Fn+K/N** for Home/End, **Fn+L/M** for Page Up/Down, **Fn+B** for Insert,
and **Fn+Backspace** for Delete. Use **Fn+1–0**, **Fn+O** and **Fn+P** for
F1–F12, and **Sym** for the printed punctuation. Ctrl and Alt combinations
go to the target while typing. Tap **Esc** first to use the app shortcuts.
Text and hex composers send after Enter. Text, Hex and LOG views all support
typing. LOG suppresses automatic ANSI replies to incoming binary data.

## Files and terminal limits

- Settings: `$XDG_CONFIG_HOME/UART/settings`, normally `~/.config/UART/settings`.
- Captures: `$XDG_DATA_HOME/UART/captures/rx-*.bin`, normally
  `~/.local/share/UART/captures/`. Files are raw received bytes, mode `0600`, with
  unique names. No transmission log or on-screen notice is mixed into them.
- Captures stop at 128 MiB or on a disk write failure. They may contain passwords
  and other target output. No networking or uploading is performed.
- The small font gives **51 columns × 8 rows**; the large font gives **43 × 6**.
  A plain serial line does not negotiate window size. If needed, on the target:
  `export TERM=xterm; stty cols 51 rows 8` (or `43` / `6`).
- Bundled glyphs cover Latin-1 and box drawing; other scripts display `?`.
  ANSI interpretation is provided by libvterm; this is not a full desktop
  terminal with mouse, clipboard or file-transfer protocols.
- No automatic baud guessing, arbitrary GPIO reassignment or software UART.
  Built-in pads are fixed by the board wiring and OS pin mux.
- Power controls switch a nominal 5V supply; they do not measure voltage or
  convert UART levels. Use an external level shifter for 1.8V or 5V signals.
  Already-enabled outputs are left alone unless you operate their button.
  Force-killing an app cannot run its power cleanup.

## Build and test

Dependencies: CMake ≥3.19, Ninja, GCC/G++, Perl, Git; desktop builds also need
SDL2 development headers. LVGL 9.5.0 and libvterm 0.3.3 are fetched at pinned
commits. Device binaries statically link these libraries and use Linux fbdev
and evdev. No SDK sysroot, SDL runtime or Python runtime is needed on the device.

Build in an isolated Debian Bookworm container:

```sh
docker build -t uart-builder -f packaging/Dockerfile .
docker run --rm -it -v "$PWD:/work" uart-builder bash
# In the container:
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j4
ctest --test-dir build --output-on-failure

cmake -S . -B build-arm64 -G Ninja -DUART_DESKTOP=OFF \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=packaging/aarch64.cmake
cmake --build build-arm64 -j4
python3 packaging/package.py
```

Build a simulator the same way on a Linux desktop with SDL2 installed; run
`build/cardputer-uart` for a real serial session or `build/cardputer-uart --demo` for sample data.
The simulated device screen is enlarged 3×. `--demo` never opens serial ports
and does not save settings. To render actual UI screenshots headlessly:

```sh
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software build/cardputer-uart --demo \
  --page terminal --screenshot screenshots/terminal.ppm
# Repeat with --page setup and --page pins, naming their .ppm files accordingly.
python3 packaging/generate-assets.py
```

`--screenshot` writes a 320×170 PPM; the asset script converts it to PNG.
`INPUT_DEV` selects an evdev keyboard and `FBDEV` selects the framebuffer on
the device if automatic/default paths differ. Missing keyboard/display access
is an explicit startup error. The framebuffer must be 320×170.

See [interface QA](docs/UI-QA.md), [validation and device checks](docs/TESTING.md), [research sources](docs/RESEARCH.md)
and [store publication](docs/PUBLISHING.md). The manifest contains the source
repository and store listing metadata; store submission is a separate step.

## License

UART is MIT licensed. LVGL and libvterm are MIT licensed and linked statically;
their licenses are included in the package. Generated DejaVu Sans Mono glyphs
retain the font's [license](assets/FONT-LICENSE.txt).
