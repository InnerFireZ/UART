# Delivered build results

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
