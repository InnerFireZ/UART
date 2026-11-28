# Validation

## Automated checks

Run `ctest --test-dir build --output-on-failure` in the documented builder.
Core checks use real Linux pseudoterminals, not mocked serial write calls.

- Settings round-trip, invalid settings rejection, file permissions.
- Hex byte parsing, NUL/high-byte handling, line endings, hex rendering.
- ANSI cursor position/color/erase, alternate screen, control keys and
  application cursor mode, scrollback limits and resizing.
- Linux keyboard translation, modifiers and 700 ms Esc tap/hold distinction.
- PTY full-duplex/binary transmission, exclusive tty lock, arbitrary baud,
  RX-only write/BREAK/modem blocking and disconnect detection.
- Capture contents, unique filenames and restrictive permissions.
- Actual LVGL UI: connect, target Ctrl+C/ESC, locked settings while connected,
  invalid and valid custom baud entry, custom text color, font changes,
  snapshots of every page, hex sending and capture finalization.
- Hold-Esc exits terminal, setup, wiring, help, notice and editor.
- Below-display keys 4–8 navigate controls without sending digits to the target;
  typing mode sends those digits unchanged, and Esc returns without TX.
- F/X/Z/C and uppercase equivalents navigate the menus; all four adjust baud.
  The same letters arrive unchanged in shell typing and text editors, Ctrl+X
  retains its send-editor action, and navigation never enables a power output.
- Power, Tools, Pins and Help select a visible action with arrows and activate
  it with Enter. Focus wraps in both directions; power activation still needs
  explicit confirmation, and repeated Enter cannot activate another action.
  Tests send text/hex through the PTY using arrow-selected Tools actions and
  reach Baud through arrow-selected Pins/Help actions.
- Live baud changes preserve the connection and reject queued TX/BREAK.
- Invalid/overflowing baud stays in the editor with a clear correction message;
  slower from custom 50 or 100 baud never increases the speed.
- RX-only keeps a terminal body even before any data, instead of an automatic
  pin guide. Enter does not open a typing-disabled notice. PTY tests verify
  received text and hex actually render, keys and ANSI queries produce no TX,
  returning from menus preserves the monitor, and hold-Esc still exits.
- Native text editor scrolls to its cursor for long commands, preserves the
  full payload and supports Home/End, native arrows and Delete at the cursor.
- Power confirmation never advertises Enable as a scrolling key. Editor hints
  distinguish applying a value from sending data. Unplug resets typing mode.
- Header/Grove 5V switches use simulated sysfs files: confirmation/cancel,
  repeat-key suppression, clean-exit switch-off, already-on preservation,
  no re-enable on exit and independent cleanup after one output fails.
- CAP startup enables only the header supply; hold-Esc/main-loop shutdown
  releases it, pre-existing power is preserved, and a missing power control
  produces a notice. Demo, USB/custom and Grove startup leave supplies off.
- LOG decoder handles every chunk boundary, noise, invalid XOR/length,
  empty/binary/control-character payloads, maximum-sized packets and reset.
  Settings retain old text/hex files and reject conflicting receive views.
  PTY UI checks render LOG text, preserve raw capture packets, emit no TX in
  RX-only, cycle all three views with V and Setup arrows, and keep V ordinary
  while typing.
- In text, hex and LOG, F/X, uppercase F/X and native Up/Down change the actual
  rendered history and return to live output. Incoming RX preserves the lines
  being read. In shell typing, native arrows and F/X still transmit unchanged.
  Held F/Up and X/Down jump to the top/bottom at 700 ms without repeat events;
  released taps never jump, and repeat events do not bypass the hold delay.

Host tests do not validate GPIO voltage, pin routing, real UART baud accuracy,
native-driver framing support or device launcher/input/display permissions.
See `BUILD-RESULTS.md` for results recorded for the delivered build.

## Required on-device checks before release

1. Install the ARM64 package. Confirm its launcher icon/name and 320×170 layout.
2. With power off and no target connected, wire header TX pin 14 to RX pin 12.
   Start 115200 8N1, local echo off. Connect and type: each byte should return
   once. Test CR/LF/CRLF, backspace, hex `00 7F 80 FF`, supported baud changes
   and a burst from another 3.3 V serial adapter. Avoid powered Cap hot-swapping.
3. Repeat through Grove yellow/white in UART mode. Verify mode restoration
   after disconnect/exit if the app was allowed to switch it. Do not connect
   a second target to the shared header at the same time.
4. Connect to a target 3.3 V TTL console using crossed TX/RX and common ground.
   Check boot logs, shell editing, Ctrl+C/D/Z, history arrows, alternate-screen
   programs, and set target `stty cols 51 rows 8` when needed.
5. Test all Fn/Sym punctuation and Ctrl+] on the actual keypad. If a custom
   kernel emits different keycodes, adapt `KeyTranslator` using captured evdev
   codes. Test hold-Esc on each page and launcher's long-Home/SIGINT exit.
6. Check RX-only produces no application TX, including replies to ANSI queries.
   For electrical receive-only use, leave Cardputer TX disconnected.
7. Test supported USB serial baud/framing/flow combinations, unplug during RX/TX,
   and DTR/RTS on an adapter that provides those lines.
8. Start/stop capture, inspect raw bytes, test storage-full behavior in an
   isolated filesystem, and verify that disconnect and exit remain responsive.
9. Test white/custom/ANSI colors, both fonts, scrollback during continuous RX,
   settings persistence and notices under the real LCD/backlight.
10. Record the working-device video required for first store submission.

For 0.2.0 also check the five action chips against keys 4–8, Enter/Esc typing
transitions, and G14/G15/GND labels on the top CAP header. Verify the header
and Grove power switches only with the target disconnected or a suitable test
load, using a meter: both outputs are 5V supplies, not UART level selection.
Confirm cancel leaves power unchanged and clean exit disables power enabled
here. Check presets/custom baud while connected and idle.
