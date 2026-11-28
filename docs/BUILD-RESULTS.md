# Delivered build results

## Arrow scroll in all receive views: 0.2.8

Terminal controls now use F/Up and X/Down to scroll the selected text, hex or
LOG view one line at a time. The header identifies the view's HISTORY state.
Holding Up/F jumps to the oldest saved line; holding Down/X returns to live
output at 700 ms. The timer works without key repeats: the real Cardputer's
tca8418c keypad advertises EV=13, without EV_REP. Releasing a tap cancels
the pending hold; both directions clamp at the ends.
Existing Alt+Up/Down page scrolling is preserved, as is target arrow/letter
input while shell typing. Incoming RX anchors the visible history as before.

A failing-before-fix PTY/UI regression reproduced arrows leaving the rendered
body unchanged. Snapshot tests cover lowercase/uppercase F/X and native arrows
in all three views, continued reception while reading history, live return,
RX-only no-TX and unchanged shell arrow/letter transmission.
Core and LVGL UI suites passed (2/2); native and ARM64 builds completed
without warnings. Timed tests check 699/700 ms, release cancellation and
repeat-event suppression in each view. Physical keypad feel remains a
user check after reopening the updated app.

## Readable binary LOG messages: 0.2.7

After enabling CAP power, the real Cardputer received data at configured
2,000,000 baud, 8N1, RX-only. The user's capture contained valid `7E` LOG
packets with readable text mixed with binary payloads. The laptop reference
reader filters those packets, while the standard terminal displays raw data.

The selectable LOG view applies the same header and printable-payload rules.
V cycles text/hex/LOG from terminal controls; Setup arrows also select it.
Raw captures remain unmodified. Tests cover fragmentation, invalid headers,
binary records, reset, persisted settings, rendered output, RX-only no-TX,
view navigation and exact raw capture contents.

Both core and LVGL UI suites passed (2/2); native and ARM64 builds completed
without warnings. Offline replay of the real 63,044-byte Cardputer capture
found 1,135 valid LOG packets and 486 printable messages. The production
decoder matched the reference reader exactly at eight read chunk sizes,
including one byte at a time. Current official store metadata and install-path
checks passed with no blocking errors; localization remains an optional
advisory and title/share-code uniqueness is checked by the store on submission.

## CAP UART buffer power: 0.2.6

Live read-only diagnosis found ttyS0 correctly open in RX-only at 2M8N1,
with user access, receiver enabled and zero hardware RX bytes. Header power
was off. The official board schematic shows the CAP UART buffer's supply and
enable depend on the switched header rail. Earlier guidance incorrectly
described this rail as optional target power only.

Top CAP startup and linking now enable that rail through the existing power
ownership/cleanup code. This also energizes 5VOUT pin 6; leave it disconnected
for passive monitoring. Clean exit disables power enabled here and preserves
power that was already on. USB/custom, Grove and demo do not auto-enable it.

A failing-before-fix LVGL regression reproduced missing startup power. Tests
cover startup, shutdown after hold-Esc, pre-existing supply preservation,
unavailable controls and the excluded routes. After the user opened 0.2.6 and
linked, CAP power read 255 and the hardware RX total increased from 0 to
12,135, then 12,313 bytes during observation, with TX remaining zero. No laptop
USB UART, target transmission or target power control was used for diagnosis.

## RX-only monitor screen: 0.2.5

A regression test reproduced the terminal being replaced by the top-header
pin guide before any bytes arrived. Enter in RX-only also opened a blocking
typing-disabled notice. The terminal body now remains a terminal at all times;
the pin guide stays on its dedicated page. RX-only shows MONITOR, and Enter
returns to live output without enabling typing or transmission.

Core and graphical UI suites passed. The new PTY tests verify actual rendered
text and hex pixels, no transmitted keys or ANSI replies, returning from
menus, and hold-Esc. Physical UART data was not injected for this fix.

## Store executable path: 0.2.4

The portal rejected 0.2.3 because `/usr/bin/uart` did not begin with the package
name `cardputer-uart`. The binary is now `/usr/bin/cardputer-uart`; the launcher,
manifest and package script use the same name. The app display name stays UART.
The official install-path policy reproduced the original rejection and is used
to check the corrected package. This update preserves the 0.2.3 interface.

## Interface QA and cleanup: 0.2.3

One independent QA agent reviewed the rendered interface and reproduced five
usability defects. All were fixed and regression-tested; repeated page text
was removed while preserving pin labels and power confirmation. See
[UI-QA.md](UI-QA.md) for the findings, final review and on-device CPU load check.

## Arrow navigation completion: 0.2.2

The 0.2.1 letter mapping reached existing arrow handlers only. Power and Tools
had no handlers, and Baud only handled left/right. A regression test reproduced
the missing Baud up/down behavior before the fix. All four directions now adjust
baud; Power, Tools, Pins and Help have a highlighted action, arrow selection and
Enter activation. Keys 4–8 retain their immediate actions. Navigation alone does
not enable power or send serial bytes; enabling still requires 6 in the notice.

Host core and LVGL integration tests passed (2/2), including arrow-selected
Power confirmation/cancel, text/hex editors, Pins/Help navigation, ordinary shell
letters and held-Enter suppression. Physical keypad and electrical checks remain
pending. Installation of this update leaves the running app untouched; reopen
UART to load the new executable.

## Controls update: 0.2.0

The controls update adds native-style 4–8 action chips, Enter/Esc typing
transitions, a dedicated live-baud page, top-header G14/G15/GND guidance and
separate confirmed header/Grove 5V switches. It preserves existing settings.
Power enabled here is tracked for clean-exit switch-off and indicated on the
terminal's Power chip. Existing output power is not silently disabled.

Host core and graphical integration checks passed (2/2), including numeric
typing, no accidental control-key TX, custom baud while connected, queued-TX
rejection, power confirmation/cancel/repeat handling and exit cleanup through
simulated sysfs files. ARM64 compilation completed without warnings. All seven
pages were rendered at 320×170 and visually inspected. The package now includes
a combined `copyright` file that Gh0st's slim documentation rules retain.

Both 5V control files were observed readable/writable on the device, initially
off. Electrical power switching and physical UART traffic have not been
tested; no actual rail was enabled during this update's checks.

## Original build: 0.1.0

Date: 2026-11-28. Version: **0.1.0**. Target: **Cardputer Zero ARM64 Linux**.

Built inside an isolated Debian Bookworm container with GCC/G++ 12.2 and
CMake 3.25.1. Host tests ran on x86-64 Linux. The device build used
`aarch64-linux-gnu-gcc/g++` and `UART_DESKTOP=OFF`.

Pinned dependency revisions:

- LVGL 9.5.0: `85aa60d18b3d5e5588d7b247abf90198f07c8a63`
- libvterm 0.3.3: `9d6d2112335080312ef8c36667fa717ded4f7daf`
- Fonts: generated DejaVu Sans Mono using `lv_font_conv@1.5.3`.

`ctest --test-dir build --output-on-failure`:

```text
1/2 Test #1: uart_core ... Passed
2/2 Test #2: uart_ui   ... Passed
100% tests passed, 0 tests failed out of 2
```

Tests exercise the scenarios listed in [TESTING.md](TESTING.md), including real
pseudoterminals and actual LVGL rendering. Compilation completed without
warnings from UART's source. The ARM64 ELF header reports `AArch64`; dynamic
dependencies are only `libc.so.6`, `libstdc++.so.6` and `libgcc_s.so.1`.
Live simulator processes also exited with status 0 after both SIGINT and
SIGTERM, exercising the launcher shutdown path.

The Debian package installs `/usr/bin/uart`, the APPLaunch desktop entry and
three launcher icon sizes. It includes app, hardware, publishing and license
documentation. It installs no systemd service, sudo rule, boot configuration
or permission-changing hook. All package files use root ownership, normal
directory permissions and an executable application binary.

Store checks used the current official
[`store_meta_policy.py`](https://github.com/CardputerZero/packages/blob/main/.github/scripts/store_meta_policy.py)
locally, with package-relative screenshot/icon paths as transformed by czdev:

```text
Blocking metadata errors: 0
Advisory: consider adding localized titles/summaries
Title/share-code uniqueness: not checked
```

As a separate read-only check, the public registry at
`https://cardputerzero.github.io/generated/registry.json` contained no exact
`UART` title/share-code or `cardputer-uart` package match on this date. This
does not reserve them or check pending submissions; recheck when publishing.

The PNG screenshots are **320×170 actual simulator captures with sample serial
data**, visually inspected for terminal, setup, wiring and help. The store
icon is 256×256; 100×100 and 80×80 launcher variants are also included.

The package has not been installed on real Cardputer Zero hardware. Electrical
loopback, actual keypad layers, Grove restoration, baud accuracy, target shells,
USB modem lines and APPLaunch behavior need the on-device checks. No GitHub
repository was created, and no package was uploaded or submitted to the store.

Subsequent device validation: the package was installed and its UI launched on
Gh0st OS 0.5.0. See [DEVICE-CHECK.md](DEVICE-CHECK.md) for the updated installation,
sandbox and remaining physical-test evidence. The paragraph above records the
state when the original delivery artifacts were built.
