# Baby Warmer Display Demo (ST7796 + RP2040)

Standalone demo of the new graphical UI for the baby warmer.
Runs on a custom RP2040 PCB with a 4.0" 320×480 ST7796S LCD
(ZJY400S110TTG01-ST7796; its touch screen is not used).

This is the `../st7735` UI, the same behaviour and the same `display.h`
API, moved to the bigger panel: every size and x position is the
ST7735 one ×2.5, the artwork (`art/render_*.py`) is re-rendered at that
scale, and the extra height (480 is 3× 160) goes into the margins and
the heat rays. The text console keeps its 21×16 grid with the font
doubled to 12×20.

Orientation: **portrait**, 320 wide × 480 tall. Checked on the real
panel (2026-12-02): colours and orientation are right with the
defaults below.

Screenshot (rendered by the host test's fake driver, graphical mode
next to text mode):
[`../docs/screenshots/portrait.png`](../docs/screenshots/portrait.png).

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
sweeping the full heater-power range, both mode icons, all 3 faces and
no face, and every fault/warning/alarm combination. Underneath, the demo
simulates a push-button pulse on `apgar_press` at boot (birth), which
starts the clock, and then presses it twice per loop: on entering step
11 (pause: the frozen readout blinks) and on leaving it (continue). It
never resets the clock, so it counts up regardless of which screen or
step is showing - the 1/5/10-minute checkpoints can still be watched,
they just come 4 s later for every loop that has passed (the pauses
don't count):

1. Comfortable, heater idle (0 %)
2. Comfortable, gentle maintain heat (~35 %)
3. Cold, heater ramping (~70 %)
4. Cold, heater at full power (100 %)
5. Warming up, approaching target (~55 %)
6. Too hot, heater off — warning + alarm
7. Sensor fallen off, safe mode — sensor icon blinks
8. Heater failure — element forced red, no rays, alarm
9. Manual mode, comfortable
10. Manual mode, cold, heating hard
11. Manual mode, no face (`BABY_NONE`), APGAR clock paused

UART output (default `pico_default_uart_pins`, 115200 baud) prints the
current step and a periodic "loop rate" measurement so you can verify
the main loop is not being stalled by the display updates.

## Architecture

```
  main.c                       — demo state cycler
  └── display.c                — state machine, blinking, dirty tracking
        ├── icons.c            — 4 status icons: FAIL, ALARM, SENSOR, MODE
        │     └── icon_bitmaps.h    (baked RGB565, input/art/render_icons.py)
        ├── baby.c              — baby face, blits one of 3 OpenMoji emoji
        │     └── face_bitmaps.h    (baked RGB565, input/art/render_faces.py)
        ├── heat_indicator.c    — resistor-style heater element + heat rays,
        │                         color-coded green..red by heater percent
        ├── apgar_timer.c       — MM:SS elapsed-time readout below the face
        │     └── digit_bitmaps.h   (baked RGB565, input/art/render_timer.py)
        ├── text_console.c      — 21x16 fixed-font ASCII console, centred
        │     └── font_bitmaps.h    (baked RGB565, input/art/render_font.py)
        ├── cue_icons.c         — thermometer + clock label icons (see below)
        │     └── cue_icon_bitmaps.h (baked RGB565, input/art/render_cue_icons.py)
        ├── gfx.c               — geometric primitives (line, circle, triangle)
        └── st7796.c            — low-level SPI + ST7796S commands
```

Layout: a 4-icon column on the left, a dim vertical divider, then the
heater element + rays centered above the baby's face, a dim horizontal
divider (touching the vertical one, so the two read as one connected
frame), and an APGAR timer (`MM:SS`, counting up) below it in the
remaining strip down to the bottom edge. See the top comment in
`display.h`/`display.c` for exact coordinates. That's
`DISPLAY_MODE_GRAPHICAL`; the other mode, `DISPLAY_MODE_TEXT`, replaces
all of it with a plain character grid - see "Text mode" below.

The bottom slot of the icon column shows the mode as a word: "AUTO"
or "MAN", both in white (`warmer_display_state_t.mode`). Until
2026-12-01 it was a gear and a hand, which users didn't like. "MANUAL"
in full doesn't fit the slot at a readable size, so it's
abbreviated, as on most controllers. MAN was orange for a day, to
stand out as the mode where staff check the baby themselves; users
wanted it white like AUTO (2026-12-02). The
font is DejaVu Sans Mono Bold, the APGAR digits' font. See
`art/render_icons.py`, `icon_text()`.

A small thermometer icon sits to the right of the face, a small clock
icon to the right of the timer (`cue_icons.c`) - plain white, permanent
labels rather than status indicators, addressing a concern raised once
the APGAR timer landed: 3 emoji faces (happy/cold/hot) are about
temperature comfort, which has nothing to do with APGAR (a checkpoint-
based newborn assessment), so showing both side by side without any
distinction read as a conceptual mismatch. Rather than removing either
one, they're now labeled at a glance instead. Deliberately not a reuse
of `icons.c`'s existing thermometer - that one's "on" state is red with
a fault-alert badge (an actual sensor problem) and its "off" state is
tuned to be nearly invisible (a quiet, inactive status) - neither
reads correctly as a permanent neutral label, so `cue_icons.c` bakes
its own plain white pair instead. Both fit in the margin either row
already had spare: the face bitmap's visible circle only fills the
center of its 200x200 box, and the timer only spans 115px of its row -
neither had to shrink.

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
252x320, centred on the screen. It's driven by a small cursor-addressed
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

## No face

`baby = BABY_NONE` (value `4`, added after the other faces so they keep
their numbers) shows no face: the face's 200x200 box is filled with the
background colour. The thermometer cue next to the face goes too:
a temperature label beside an empty space reads as odd. The horizontal
divider, which crosses that box and is redrawn with every face, stays. It's for states where the skin reading isn't meaningful (manual
mode: the sensor often isn't on a baby; safe mode: the reading isn't
trusted), where any face would mislead. Going back to a face draws it
as usual.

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
('0'-'9' + ':') is baked the same way as the icons/face artwork:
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

The baby figure and status icons used to be drawn procedurally (circles/
lines/triangles at runtime); both are now pre-rendered offline
(`input/art/render_*.py`, cairo + supersampling, or rsvg-convert for the
OpenMoji SVGs) and baked into flash as RGB565 bitmaps, then blitted with
`st7796_draw_bitmap()` — much cleaner edges than on-device primitives
can produce, still no RAM cost (bitmaps are `const`, read straight from
flash). The heater element/rays stay procedural since they change
continuously with heater percent — a bitmap can't represent that.

## Integration plan

Once the demo looks good on the PCB:

1. Drop `st7796.c/h`, `gfx.c/h`, `icons.c/h`, `icon_bitmaps.h`,
   `baby.c/h`, `face_bitmaps.h`, `heat_indicator.c/h`,
   `apgar_timer.c/h`, `digit_bitmaps.h`, `text_console.c/h`,
   `font_bitmaps.h`, `cue_icons.c/h`, `cue_icon_bitmaps.h`,
   `display.c/h`
   into the existing warmer project.
2. Add the same lines to its `CMakeLists.txt`.
3. In the warmer's main loop:
   - Call `display_init()` once at startup.
   - Build a `warmer_display_state_t` from existing state variables.
   - Call `display_update(&state, now_ms)` once per loop pass.

`display_update()` is idempotent and uses dirty-tracking, so calling
it every loop costs <1 ms in the typical case. The PID, button
scanning, and 7-segment refresh remain undisturbed.

## Performance notes

The screen is 9× bigger than the ST7735's, so everything takes longer
to send. At 32 MHz SPI (31.25 MHz actual on a 125 MHz RP2040):

- A full screen is 320×480×2 = 307 200 bytes, ~80 ms. That happens at
  `display_init()` and when `screen_mode` switches (plus a full
  repaint of the graphical UI, ~115 ms in all).
- A face change (200×200, 80 KB) is ~20 ms; an icon (70×70, ~10 KB)
  ~2.5 ms; a timer tick (5 glyphs, ~9 KB) ~2.5 ms; a heater change
  (procedural, many small rects) a few ms.
- So the old "every `display_update()` path is under 5 ms" no longer
  holds for face changes and screen-mode switches. These are rare
  (state changes, not every loop), but if the PID loop can't take a
  20 ms gap, the SPI clock can go up (the ST7796S usually runs fine
  at 40-62.5 MHz) or the transfers can move to DMA.

Flash: the baked artwork is ~430 KB (faces 240 KB, icons 98 KB, font
45 KB, digits 42 KB), the demo firmware 461 KB in all - fine for the
Pico's 2 MB.

## Artwork attribution

The 3 baby-face emoji (`face_bitmaps.h`) are from
[OpenMoji](https://openmoji.org/) — 😊 U+1F60A, 🥶 U+1F976, 🥵 U+1F975 —
fetched from `openmoji_src/`, License: CC BY-SA 4.0. The FAIL, ALARM
and SENSOR icons (`icon_bitmaps.h`) and the 2 cue icons
(`cue_icon_bitmaps.h`) are original artwork rendered for this project.
The MODE icon's words "AUTO"/"MAN" (also `icon_bitmaps.h`) and the
APGAR timer digits (`digit_bitmaps.h`) are rendered from the system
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
art keeps its own license, separate from the code: the OpenMoji-derived face bitmaps (CC BY-SA
4.0), the DejaVu Sans Mono Bold-derived APGAR digits (Bitstream Vera-derived license,
permissive), and the X11 misc-fixed-derived text-console font (public domain, per its own
`COPYRIGHT` property) — see "Artwork attribution" above for details on each.

## Color or orientation wrong?

Both are compile-time options in `st7796.h` (or `-D` on the compiler
command line):

- `ST7796_MADCTL`, default `0x48` (MX | BGR, portrait; right on the
  ZJY400S110TTG01 panel). Upside down:
  `0x88`. Red and blue swapped: clear bit 3 (`0x40` / `0x80`).
- `ST7796_INVERT`, default `0` (right on the ZJY400S110TTG01 panel). Set to `1` if black shows as white
  (some panel batches need display inversion on).
