# Baby Warmer Display Demo (ST7796 + RP2040)

Standalone demo of the new graphical UI for the baby warmer.
Runs on a custom RP2040 PCB with a 4.0" ST7796S LCD
(ZJY400S110TTG01-ST7796; its touch screen is not used), in
**landscape**: 480 wide × 320 tall.

This is the `babies` branch: the `landscape` branch with the emoji
faces replaced by pictures of the whole baby. The portrait version (the `../st7735`
UI at ×2.5 filling the whole 320×480 screen, checked on the panel) is
the tag `portrait-base`.

Layout (2026-12-08): the icon column on the left is the `../st7735`
one at exactly ×2, with its first three icons (FAIL, ALARM, SENSOR). The middle is a **picture of the baby**
on its back, 323×262, coloured and decorated for its temperature, with
the skin probe on it (see "The baby pictures" below). Right of it, the
**heater power** as a vertical bargraph with HEATER and the percent
under it. The bottom row, the full width, has the **APGAR clock** on
the left, the **mode** (AUTO or MANUAL) in the middle and the
**temperature setpoint** (SET) on the right. Dim grey lines are the
borders between them. The heater element and its rays above the face
are gone: staff read the rays as hair. The text console keeps its
21×16 grid with the font doubled to 12×20, which fills the screen's
height exactly.

```
 +------+--------------------------+-------+
 | /!\  |                          | [   ] |
 |      |        (the baby,        | [###] |
 | bell |      head to the right)  | [###] |
 |      |                          | HEATER|
 | ther |                          |  70%  |
 +------+---+--------+------------+-------+
 |  00:43 (c) | MANUAL |  SET 36.5 °C       |
 +------------+--------+--------------------+
   0     66  150      260          390    479
```

Screenshots (rendered by the host test's fake driver) are in
[`../docs/screenshots/`](../docs/screenshots/):
`landscape-v1-set-above-heater.png` is the first version, with the
setpoint on top; `landscape-v2-heater-above-set.png` has the heater on
top (swapped 2026-12-02); `landscape-v3-bargraph-on-top.png` has the bargraph above the HEATER
caption and number, level with the heater element it belongs to;
`landscape-v4-manual-shows-power.png` is the last emoji version, auto
mode next to manual mode (the SET row shows the heater power).
`babies-v1.png` is the first baby version (the first sketch, with
emoji); `babies-v2-sketch2-words.png` is the second sketch with the
words; `babies-v3-all-states.png` every state before the bottom row
and the bar changed (`babies-v4-clock-left-red-bar.png`).
`babies-v5-all-states-warming-up.png` is the current one: every baby
state in auto with the sensor on, auto with the sensor off (the "on"
half of the blink) and manual mode (the neutral baby, no probe).

**Checked on the real panel** (2026-12-02): with `ST7796_MADCTL`
`0x28` (portrait's `0x48` rotated a quarter turn) the orientation and
colours are right. The other landscape, rotated 180°, would be `0xE8`
(see "Color or orientation wrong?").

## Wiring

Pin names as printed on the module's header:

| Module pin | RP2040 GPIO | Notes |
|-----------:|:-----------:|:------|
| CLK        | GPIO 22     | spi0 SCK |
| MOS        | GPIO 23     | spi0 TX (MOSI) |
| CS1        | GPIO 25     | LCD chip select, software-controlled |
| DC         | GPIO 24     | data/command, software-controlled |
| RES        | GPIO 21     | reset, software-controlled |
| BLK        | GPIO 20     | backlight, high = on (drives the module's NPN, ~2.6 mA) |
| VCC        | 3.3 V       | |
| GND        | GND         | |
| MIS        | -           | MISO, not connected (nothing is read back) |
| CS2        | 3.3 V       | touch chip select: tie high, touch is unused |
| PEN        | -           | touch interrupt, not connected |

## Build

Same toolchain setup as plan2040 (`../plan2040/README.md`, "Building")
and picoos. The ARM compiler is not on `$PATH`; it lives inside the
SDK tree, so `PICO_TOOLCHAIN_PATH` is required (without it cmake stops
with "Compiler 'arm-none-eabi-g++' not found"). Slackware paths, adjust
for your system:

```sh
export PICO_SDK_PATH=/home/leon/pico/pico-sdk
export PICO_TOOLCHAIN_PATH=/home/leon/pico/pico-sdk/toolchain/gcc-arm-none-eabi-10.3-2021.10
export CMAKE_FIND_ROOT_PATH=$PICO_TOOLCHAIN_PATH
export CMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER
export CMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY
export CMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY

cd input
mkdir -p build && cd build
cmake ..                     # add -DAPGAR_FAST_DEMO=OFF for real 1/5/10 min checkpoints
make -j$(nproc)
```

Flash `build/warmer_display_demo.uf2` to the board (hold BOOTSEL, plug
in USB, copy the file).

Host test (no board needed; runs `display.c` against a fake ST7796 that
draws into a framebuffer and checks the pixels), from the repo root:

```sh
make -C tests/host check
```

## What the demo does

It boots into a few seconds of `DISPLAY_MODE_TEXT`, typing out a sample
status screen one `clear`/`seek`/`write` command at a time (paced so
it's watchable), holds it, then switches to `DISPLAY_MODE_GRAPHICAL`
and cycles through 11 warmer states, 4 seconds each, then loops -
sweeping the full heater-power range, both mode icons, all the baby
pictures, and every fault/warning/alarm combination. Underneath, the demo
simulates a push-button pulse on `apgar_press` at boot (birth), which
starts the clock, and then presses it twice per loop: on entering step
11 (pause: the frozen readout blinks) and on leaving it (continue). It
never resets the clock, so it counts up regardless of which screen or
step is showing - the 1/5/10-minute checkpoints can still be watched,
they just come 4 s later for every loop that has passed (the pauses
don't count):

1. Comfortable, heater idle (0 %)
2. Comfortable, gentle maintain heat (~35 %), setpoint being adjusted
   to 37.0 °C (blinks)
3. Cold, heater ramping (~70 %)
4. Cold, heater at full power (100 %)
5. Warming up, approaching target (~55 %)
6. Too hot, heater off — warning + alarm
7. Sensor fallen off, safe mode — sensor icon blinks
8. Heater failure — `--%`, empty bargraph, alarm
9. Manual mode, comfortable
10. Manual mode, cold, heating hard
11. Manual mode, `BABY_NONE` (the neutral picture), APGAR clock paused

The setpoint is 36.5 °C in the auto-mode steps; in the manual-mode
steps the SET row shows the heater power instead. The bargraph follows
the heater percent of each step, and step 8 (heater failure) shows
`--%` and an empty bar.

UART output (default `pico_default_uart_pins`, 115200 baud) prints the
current step and a periodic "loop rate" measurement so you can verify
the main loop is not being stalled by the display updates.

## Architecture

```
  main.c                       — demo state cycler
  └── display.c                — state machine, blinking, dirty tracking
        ├── icons.c            — 4 status icons: FAIL, ALARM, SENSOR, MODE
        │     └── icon_bitmaps.h    (baked RGB565, input/art/render_icons.py)
        ├── baby.c              — the baby picture + probe, decoded row by row
        │     └── baby_bitmaps.h    (RLE RGB565, input/art/render_babies.py)
        ├── apgar_timer.c       — MM:SS elapsed-time readout, bottom left
        │     └── digit_bitmaps.h   (baked RGB565, input/art/render_timer.py)
        ├── panel.c             — heater bargraph (right) + SET (bottom right)
        │     └── panel_bitmaps.h   (baked RGB565, input/art/render_panel.py)
        ├── text_console.c      — 21x16 fixed-font ASCII console, centred
        │     └── font_bitmaps.h    (baked RGB565, input/art/render_font.py)
        ├── cue_icons.c         — the clock label icon (see below)
        │     └── cue_icon_bitmaps.h (baked RGB565, input/art/render_cue_icons.py)
        ├── gfx.c               — geometric primitives (line, circle, triangle)
        └── st7796.c            — low-level SPI + ST7796S commands
```

Layout: a 3-icon column on the left, a dim vertical divider, the baby
picture, then the heater column; under all three a dim horizontal
divider and the bottom row: the APGAR timer (`MM:SS`, counting up)
left, the mode word in the middle, SET right, short dim dividers
between them. The mode word was the icon column's 4th slot, left of
the timer, until 2026-12-09: swapped, so the clock is in the corner. The
lines touch, so they read as one frame. See the top comment in
`display.c` for exact coordinates. That's
`DISPLAY_MODE_GRAPHICAL`; the other mode, `DISPLAY_MODE_TEXT`, replaces
all of it with a plain character grid - see "Text mode" below.

The bottom row's middle shows the mode as a word: "AUTO"
or "MANUAL", both in white (`warmer_display_state_t.mode`). Until
2026-12-01 it was a gear and a hand, which users didn't like. On the
ST7735 and in portrait it is "MAN": "MANUAL" didn't fit the slot at a
readable size. In landscape users wanted "MANUAL" in full
(2026-12-02), so the two words get a wider cell than the other icons,
62x56 (it was the icon column's width; now centred in x 151..259). Both
words have the same letter size, fitted to "MANUAL" (users chose that
over keeping "AUTO" bigger), so "AUTO" is smaller than in portrait.
MAN was orange for a day, to stand out as the mode where staff check
the baby themselves; users wanted it white like AUTO (2026-12-02). The
font is DejaVu Sans Mono Bold, the APGAR digits' font. See
`art/render_icons.py`, `icon_text()`.

A small clock icon sits to the right of the timer (`cue_icons.c`), a
plain white permanent label: the timer is about APGAR, not about
temperature. With the emoji faces a thermometer icon next to the face
said the opposite; the baby pictures don't need it (they show cold and
hot themselves), so it's no longer drawn.

## The baby pictures

`baby_draw()` (`baby.c`) shows one of four pictures, from Leon's line
art (`art/babies/`, the second sketch of 2026-12-09, see its
`ORIGINAL_README.md`), turned a quarter turn
clockwise so the baby's head is on the right, the side of the warmer's
pole, where the real baby's head lies. As a turn (not a mirror image)
it keeps the baby's left side at the bottom of the screen, nearest the
nurse, like the real baby. White background in all four.

| `baby` | Picture |
|---|---|
| `BABY_OK` | comfortable: pink skin, smiling |
| `BABY_COLD` | too cold: blue skin, unhappy, **COLD** in blue above the baby |
| `BABY_HOT` | too hot: red skin, unhappy, **HOT** in red above the baby |
| `BABY_WARMING` | warming up: the neutral picture, with **WARMING UP** in orange under the baby while the sensor is on |
| `BABY_NONE` | neutral: the same without words: the skin reading isn't meaningful (manual mode, safe mode), so no state is shown |

The skin probe on the baby's upper belly follows `sensor_connected`:
taped on, with a yellow cable, while connected; when not, it blinks
between a red probe with a red glow, an orange cable and a warning
triangle, with **CHECK SENSOR** in red under the baby, and no probe
(and no text) at all, on the slow blink with the SENSOR icon. The text
is under the baby, not above, so it doesn't cover COLD or HOT when both
are shown. Only two boxes are redrawn for the blink: the probe's
(118×170) and the text's (241×26), a layer of its own. The cable runs
off the picture's top edge.

**Manual mode** (`mode` = `MODE_MANUAL`) always shows the neutral baby
without the probe, whatever `baby` and `sensor_connected` say: staff run
the heater by hand, so the skin reading isn't what the screen is about
(2026-12-09). No COLD/HOT, no blinking probe or CHECK SENSOR there; the
SENSOR icon still shows the sensor.

The words are written by `art/render_babies.py` (DejaVu Sans Bold,
`WORDS` and `CHECK_SENSOR` at its top: text, place, size, colour).

**CHECK SENSOR** and **WARMING UP** share their place under the baby
and never show together: CHECK SENSOR while the sensor is off (and
WARMING UP not then), WARMING UP for `BABY_WARMING` with the sensor
on. Each is a small text layer, not a picture of its own (memory).

The pictures are run-length encoded (`art/render_babies.py`; 158 KB for
the four, both probes and the two texts, against 677 KB raw) and decoded a row at a
time into a 646-byte line buffer, with the probe laid over it.

## Text mode

`warmer_display_state_t.screen_mode` picks between the graphical UI
above (`DISPLAY_MODE_GRAPHICAL`, value `0`, the default) and a
full-screen ASCII text console (`DISPLAY_MODE_TEXT`, value `1`). `0` is
deliberately the graphical default: any caller that doesn't yet know
about `screen_mode` - including every existing state struct in this
demo and in picoos once re-imported - leaves it zero-initialized and
keeps getting today's graphical UI unchanged. This mirrors how
`apgar_start` was added: purely additive, no existing behavior moves.
(`apgar_start` itself has since been replaced by `apgar_press` +
`apgar_reset`, see below - the one non-additive change so far.)

The text console is a 21-column x 16-row grid of a baked 12x20 bitmap
font (`font_bitmaps.h`, full printable ASCII 32-126) - transcribed
pixel-for-pixel from a real hand-drawn bitmap font (`art/fonts/6x10.bdf`,
the classic xterm/X11 "fixed" font), with every pixel doubled, not
rendered from a vector font like the rest of the artwork - see
`art/render_font.py` for why that distinction matters. The grid is the
ST7735's, so `TEXT_COLS` and the API stay the same; at 12x20 it is
252x320: the screen's full height, centred left to right. It's driven by a small cursor-addressed
command set, not a framebuffer the caller fills in:

```c
state.text.cmd = TEXT_CMD_CLEAR;   // or SEEK or WRITE
state.text.seq++;                  // bump to fire `cmd` - REQUIRED every command
state.text.row = 3;                // SEEK's target row (ignored otherwise)
strncpy(state.text.line, "Heater: 42 %", TEXT_COLS);
```

- `TEXT_CMD_CLEAR` - wipes the screen, cursor back to row 0.
- `TEXT_CMD_SEEK` - moves the cursor to `.row` (0..15), no drawing.
- `TEXT_CMD_WRITE` - blits `.line` at the cursor's row (blank-padded
  to 21 columns, so a shorter line fully erases a longer previous one),
  then advances the cursor by one row - so printing several lines in a
  row only needs one `SEEK` up front, like a simple terminal.

Only one command executes per `display_update()` call, and it fires on
a `seq` bump - the same edge-detection `apgar_press` uses - so
`seq` must increase (not just `cmd` change) every time you want a
command to run. `display.c` owns the cursor row entirely; the caller
never tracks position itself. Switching `screen_mode` at either edge
clears the screen and forces a full repaint of whichever mode is being
entered, and the APGAR clock keeps running underneath regardless of
which mode is on screen. See the top comment in `display.h` for the
full struct.

## Setpoint and heater panel

`panel.c`, glyphs from `art/render_panel.py` (the APGAR digits' font).
The heater column right of the picture: the bargraph, then HEATER and
the percent; its rows' y positions are `PANEL_*` in `panel.h`. SET in
the bottom row, right, as one line: `SET 36.5 °C`.

- **SET** and the setpoint, big (48 px tall): `36.5 °C`. Two new fields in
  `warmer_display_state_t`, both additive:
  - `setpoint_x10` (`uint16_t`, 0.1 °C: `365` = 36.5 °C). `0` means
    "no setpoint" and shows `--.-`, so a caller that doesn't know the
    field gets that. Values over 99.9 show 99.9; below 10.0 there is no
    leading zero (` 9.5`).
  - `setpoint_editing` (`bool`): while true, the value blinks
    (shown/blank) on the shared 500 ms blink, like the paused APGAR
    clock, so staff see it is being adjusted. The °C stays.
- **Manual mode** (`mode` = `MODE_MANUAL`): the temperature setpoint
  doesn't apply, so it isn't shown. SET shows the heater power
  instead, big (`45%`, `--%` when failed) - in manual mode that's what
  staff set - and the small percent under HEATER is left blank, so the
  number appears once. `setpoint_editing` blinks it the same way.
  Switching modes blanks the number first (the two layouts differ).
- **HEATER**, the heater output as a number (`70%`, auto mode only) and
  a vertical bargraph of 10 segments, filling from the bottom. No new
  field: it shows `heater_percent` and `heater_failed`.
  - Lit segments = percent / 10 rounded up, so any output at all
    lights one (1-10 % = 1 segment, 100 % = 10).
  - Lit segments are bright red at any percent (2026-12-09; before, a
    colour scale from grey at low power to orange at full). Unlit
    segments are a dim outline.
  - `heater_failed`: `--%` and all segments unlit (a fault, not heat).

## APGAR clock

The APGAR timer shows elapsed time since birth so staff can see at a
glance when the next scheduled APGAR check is due, without a separate
wall clock. The display owns the clock itself: the state struct only
carries two momentary inputs, each acting on a rising edge (e.g. a
push button, wired upstream):

| Field | State before the edge | Effect |
|---|---|---|
| `apgar_press` | stopped at 00:00 | runs from 00:00 |
|               | running | paused: the time freezes |
|               | paused | runs on from the frozen time |
| `apgar_reset` | any | stopped at 00:00 (the next press starts it) |

How it looks: **stopped** is a steady `00:00` (power-up, after a reset);
**running** counts up, flashing around the checkpoints (below);
**paused** blinks the frozen `MM:SS` on the shared blink timer, with
no checkpoint flash (the time isn't moving, so no check is "due") - so
an accidental press is noticed. Continuing goes on from the frozen
value at once: the pause doesn't count. A reset was wanted so one
accidental press can't lose the time since birth: it is a separate
input (a long press, detected upstream), while a short press only
pauses/continues. If both edges come in the same call, the press is
applied first, then the reset.

The caller never computes elapsed time itself; `display.c` tracks
`now_ms` internally and derives `MM:SS` (capped at `99:59`) from it.
The demo here simulates the button presses in `main.c`. The digit font
('0'-'9' + ':') is baked the same way as the icons:
rendered with cairo (DejaVu Sans Mono Bold, supersampled) into
fixed-size glyph cells, then blitted — no on-device text layout or font
rendering needed.

Real APGAR scores are taken at specific checkpoints (1 and 5 minutes
after birth always, 10 minutes too if the score is still low), not
read continuously - so the readout flashes for a 15-second window
around each checkpoint, in sync with the shared blink timer, as a
"score now" cue (`apgar_timer.c`'s `apgar_timer_in_checkpoint_window()`).
The flash is a solid block - black digits on a filled yellow cell (same
yellow as the warning icon), not just colored text - a plain color swap
on such small digits read as too subtle on the bench. Outside those
windows it's a plain white-on-black elapsed-time readout.
`APGAR_FAST_DEMO` (a `CMakeLists.txt`
option, **ON by default in this bench-prototype build**) shrinks the
checkpoints from minutes to seconds (10 s/25 s/40 s) so the flash can
be previewed in under a minute instead of waiting for the real
intervals - turn it OFF (`-DAPGAR_FAST_DEMO=OFF`) for anything
resembling a real deployment.

The status icons used to be drawn procedurally (circles/lines/
triangles at runtime); they, the digits and the baby pictures are now
pre-rendered offline (`input/art/render_*.py`, cairo + supersampling,
or PIL) and baked into flash as RGB565, then blitted with
`st7796_draw_bitmap()` — much cleaner edges than on-device primitives
can produce, still no RAM cost (bitmaps are `const`, read straight from
flash). The bargraph is drawn with plain rectangles.

## Integration plan

Once the demo looks good on the PCB:

1. Drop `st7796.c/h`, `gfx.c/h`, `icons.c/h`, `icon_bitmaps.h`,
   `baby.c/h`, `baby_bitmaps.h`,
   `apgar_timer.c/h`, `digit_bitmaps.h`, `text_console.c/h`,
   `font_bitmaps.h`, `cue_icons.c/h`, `cue_icon_bitmaps.h`,
   `panel.c/h`, `panel_bitmaps.h`, `display.c/h`
   into the existing warmer project.
2. Add the same lines to its `CMakeLists.txt`.
3. In the warmer's main loop:
   - Call `display_init()` once at startup. It draws the screen with
     the backlight off; call `display_backlight(true)` when it should
     be seen (e.g. after a start-up text screen is up).
   - Build a `warmer_display_state_t` from existing state variables.
   - Call `display_update(&state, now_ms)` once per loop pass.

`display_update()` is idempotent and uses dirty-tracking, so calling
it every loop costs <1 ms in the typical case. The PID, button
scanning, and 7-segment refresh remain undisturbed.

## Performance notes

The screen is 7.5× the ST7735's pixels, so everything takes longer to
send. At 32 MHz SPI (31.25 MHz actual on a 125 MHz RP2040):

- A full screen is 480×320×2 = 307 200 bytes, ~80 ms. That happens at
  `display_init()` and when `screen_mode` switches (plus a full
  repaint of the graphical UI, ~110 ms in all).
- A picture change (323×262, 169 KB) is ~45 ms (estimated from the
  SPI rate, not measured on the board), plus decoding; the probe's
  blink (118×170 + 241×26, 52 KB) ~14 ms every 500 ms while the sensor
  is off;
  an icon (56×56, ~6 KB) ~1.6 ms; a timer tick (5 glyphs, ~6 KB)
  ~1.5 ms; a setpoint change (4 glyphs, ~12 KB) ~3 ms; a heater change
  (the percent and bargraph) under 2 ms.
- So the ST7735's "every `display_update()` path is under 5 ms" no
  longer holds for picture changes, the probe blink and screen-mode
  switches. If the PID loop can't take a ~45 ms gap, the SPI clock can
  go up (the ST7796S usually runs fine at 40-62.5 MHz) or the
  transfers can move to DMA.

Flash: the baked artwork is ~354 KB (pictures 158 KB, icons 64 KB,
panel 55 KB, font 45 KB, digits 27 KB), the demo firmware 388 KB in all -
fine for the Pico's 2 MB.

## Artwork attribution

The baby pictures (`baby_bitmaps.h`) are from Leon's line art
(`art/babies/`), original artwork for this project; their words (COLD,
HOT, CHECK SENSOR) are rendered from DejaVu Sans Bold (the same
permissive license as DejaVu Sans Mono, below). The FAIL, ALARM
and SENSOR icons (`icon_bitmaps.h`) and the 2 cue icons
(`cue_icon_bitmaps.h`) are original artwork rendered for this project.
The MODE icon's words "AUTO"/"MANUAL" (also `icon_bitmaps.h`), the
APGAR timer digits (`digit_bitmaps.h`) and the panel's digits and
labels (`panel_bitmaps.h`) are rendered from the system
font DejaVu Sans Mono Bold (Bitstream Vera-derived license, permissive,
redistributable) — only the resulting baked bitmap is embedded, no
font file is shipped. The text-console font (`font_bitmaps.h`) is
instead transcribed pixel-for-pixel from `art/fonts/6x10.bdf`, the X11
"misc-fixed" family's 6x10 face (the classic xterm default font) —
its own embedded `COPYRIGHT` property reads "Public domain terminal
emulator font. Share and enjoy." Two earlier attempts baked this font
from DejaVu Sans Mono the same way as the digits (bold, then regular,
anti-aliased or thresholded); both read as ragged/blurry at 6px wide
compared to a real hand-drawn pixel font — see `art/render_font.py`
for the full story and why the fix wasn't anti-aliasing.

## License

This project's code is licensed under the [MIT License](../LICENSE). The bundled third-party
art keeps its own license, separate from the code: the DejaVu Sans Mono Bold-derived APGAR digits (Bitstream Vera-derived license,
permissive), and the X11 misc-fixed-derived text-console font (public domain, per its own
`COPYRIGHT` property) — see "Artwork attribution" above for details on each.

## Color or orientation wrong?

Both are compile-time options in `st7796.h` (or `-D` on the compiler
command line):

- `ST7796_MADCTL`, default `0x28` (MV | BGR, landscape; right on the
  ZJY400S110TTG01 panel). That is the portrait `0x48` (MX | BGR)
  turned a quarter turn. The other landscape, rotated 180°: `0xE8`.
  Red and blue swapped: clear bit 3.
- `ST7796_INVERT`, default `0` (right on the ZJY400S110TTG01 panel). Set to `1` if black shows as white
  (some panel batches need display inversion on).
