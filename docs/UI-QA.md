# Interface QA: 0.2.3

Checked 2026-11-28. One independent QA subagent reviewed all seven actual
320x170 LVGL screens, keyboard flows and affected popups. The final exploratory
harness and both automated regression suites passed after the fixes below.

| Reproduced issue | Verified correction |
| --- | --- |
| Power popup called 6 a scrolling key while 6 enabled 5V | Hint uses F/X for scrolling; enable/cancel actions remain explicit |
| Invalid baud displayed `stoi` and discarded input | Clear inline range validation; input stays editable |
| Long commands hid their end | Native scrolling text area, visible cursor and cursor editing |
| Unplug left terminal in typing mode | Disconnect restores controls and OFFLINE state |
| Slower changed custom 50 baud to 300 | 50 is the minimum preset; decreasing cannot increase speed |

Baud, Power and Tools now omit repeated prose. Essential pin numbers, printed
G14/G15/GND labels, fixed 3.3V signaling, 5V output states, backfeed warning and
power confirmation remain. Editor hints say Send for text/hex composers and
Apply for settings. The existing neon-red/black interface and white/custom
terminal colors are preserved.

The reviewer inspected selection visibility, clipping, contrast, all-page
F/X/Z/C and native-arrow navigation, 4-8 shortcuts, Enter/Esc, held Enter,
editor retention, long-command scrolling, power confirmation and unplug.
No blocking interface defect remained in the reviewed flows.

## Cardputer CPU load check

A separate temporary ARM64 probe ran on the actual Cardputer using Linux
pseudoterminals and a 320x170 display rendered into RAM. It did not access
the physical UART pads, framebuffer, keypad or real power outputs. Each case
fed 200,000 bytes in 1,000-byte batches paced at 5ms intervals, equivalent to
the nominal byte rate of 2 Mbaud 8N1. Timings include application/render work
and menu movement; total duration also includes startup and capture sync.

| Font | Receive view | Total ms | UI-step p95 ms | UI-step maximum ms |
| --- | --- | ---: | ---: | ---: |
| 10 px | VT100 | 1078.63 | 9.48 | 15.17 |
| 10 px | Hex | 1081.74 | 10.21 | 14.27 |
| 12 px | VT100 | 1012.07 | 8.24 | 12.55 |
| 12 px | Hex | 1012.56 | 8.88 | 13.01 |

All four captures matched the full input byte for byte. Receive-only mode
emitted no bytes, navigation remained usable, and 700ms hold-Esc exit passed.
These are CPU/pipeline measurements, not a measurement of physical UART baud
accuracy, sustained electrical reception or framebuffer flush latency.

## Remaining release checks

Check the final build on the physical LCD/keypad, test wired UART reception
and transmission against a known target, and measure 5V output behavior before
claiming electrical validation. The store's first-release device video is
still required. Nothing has been submitted to the store.
