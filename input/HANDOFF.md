# Handoff to babywarmer (plan2040): the ST7796 display, landscape with the baby pictures

This is the `babies` branch: the `landscape` branch with a picture of
the whole baby instead of the emoji face, and a new layout round it.
The sections below are newest first; from "Changes to
`warmer_display_state_t`" on it is the `landscape` branch's note,
which still holds.

## Importing into plan2040 (`apps/babywarmer/tft/st7796/`)

plan2040 has branch `babies` @ `b0e85e1` (or `6a65f6b`, if the
backlight below is already in). This update (the commit that last
changed this file; `git log -1 -- input/HANDOFF.md`) brings two things
since `b0e85e1`, both with the same file list (re-copy, nothing to
delete, no build edits):

- **WARMING UP** (2026-12-10): for `BABY_WARMING` with the sensor on,
  **WARMING UP** in orange under the baby, in CHECK SENSOR's place;
  the two never show together (sensor off: CHECK SENSOR blinks
  instead). A small text layer over the neutral picture, not a
  picture of its own. Manual mode and `BABY_NONE`: no text. No API
  change; `baby.c`, `baby.h` (comments) and `baby_bitmaps.h` changed.
  The demo is 388 KB (+12 KB). Tested: firmware build; host test
  (WARMING UP only for the warming baby with the sensor on, CHECK
  SENSOR instead with it off, neither on the blink's off half, for
  other states or in manual mode; the mutation of showing WARMING UP
  for every state fails it). Screenshot of every state:
  `docs/screenshots/babies-v5-all-states-warming-up.png`.
- **Backlight control**, as plan2040 asked (2026-12-10; `6a65f6b`):

1. Re-copy, unmodified, the same files as for `b0e85e1` (the list in
   step 1 of "From `79edc7f`" below). Nothing to delete, no build
   edits.
2. **`display.h` gained `void display_backlight(bool on);`** (true =
   lit; a thin wrapper round `st7796_backlight()`).
3. **`display_init()` now leaves the backlight OFF.** `st7796_init()`
   makes the LED pin an output, low (it used to switch it on as its
   first step). `display_init()` still initialises the panel and draws
   the warmer screen, in the dark; `display_update()` draws as before,
   lit or not. So plan2040 must call `display_backlight(true)` itself,
   once there's something to show - without it the screen stays dark.
4. `warmer_display_state_t` is unchanged.

Changed files: `display.h`, `display.c`, `st7796.c`, `st7796.h`
(comment only); `main.c` (the demo lights it right after
`display_init()`, so the bench demo looks as before) and the host test
are not in `tft/`.

Tested: the firmware builds (376 KB); the host test checks the
backlight is off after `display_init()` (with the warmer screen drawn),
on after `display_backlight(true)`, off after `display_backlight(false)`.
The host fake models the pin (its `st7796_init()` sets it off like the
real one); the real driver's pin itself was not checked on the board.

### From `79edc7f` (the `landscape` copy) to `b0e85e1`

What plan2040 did for `b0e85e1`, kept for reference:

1. Re-copy, unmodified, from `../st7796/input/` into `tft/st7796/`:

   ```
   st7796.c st7796.h panel.c panel.h panel_bitmaps.h
   gfx.c gfx.h
   icons.c icons.h icon_bitmaps.h
   baby.c baby.h baby_bitmaps.h          <- baby_bitmaps.h is new
   apgar_timer.c apgar_timer.h digit_bitmaps.h
   text_console.c text_console.h font_bitmaps.h
   cue_icons.c cue_icons.h cue_icon_bitmaps.h
   display.c display.h
   ```

2. **Delete** `tft/st7796/face_bitmaps.h` (no longer used; the st7735's
   own `face_bitmaps.h` stays) and `tft/st7796/heat_indicator.c/h`
   (gone, see "Clock in the corner, red bargraph" below; the st7735's
   stay).
3. `tft/README.md`: the st7796 row's source becomes branch `babies` @
   the new commit; in the file list, `face_bitmaps.h` and
   `heat_indicator.c/h` are st7735-only and `baby_bitmaps.h`
   st7796-only (the `both:` line no longer holds for those).
4. **One build edit:** `heat_indicator.c` is st7735-only now. In
   `configs/babywarmer.cmake` it moves from the common `list(APPEND
   tft_src ...)` to the st7735 branch (`set(tft_src st7735.c
   heat_indicator.c)`), and in `tests/host/Makefile` (bwsim) from
   `TFTC` to `TFTO35` (`st7735 heat_indicator $(TFTC)`). Otherwise
   `display.h`'s struct and API are the same as at `79edc7f` (no new
   fields), so `dev/tft.cpp` and `prog/tftwire.cpp` need no edit. Only `display.h`
   is used by plan2040; `baby.h`'s internal API changed, but nothing
   there calls it.
5. Expect longer redraws in bwsim's timing: a baby-state change now
   redraws a 323x262 picture (~45 ms of SPI, against ~13 ms for the
   160x160 face), and while the skin sensor is off the probe blinks
   (~14 ms every 500 ms). Start-up is a little longer too.

6. Build both panels (`BABYWARMER_TFT=st7796` and `st7735`) and bwsim:
   the st7735 must still find its `heat_indicator.c`. The demo here is
   376 KB of flash (it was 396 KB at `79edc7f`).

What the babywarmer side will see, against `79edc7f` (screenshots:
`docs/screenshots/babies-v3-all-states.png` for every baby state,
`babies-v4-clock-left-red-bar.png` for the final bottom row and bar):

- The emoji face is a picture of the whole baby, head to the right:
  blue with **COLD** above it for `BABY_COLD`, red with **HOT** for
  `BABY_HOT`, smiling for `BABY_OK`, neutral for `BABY_WARMING` and
  `BABY_NONE` (since 2026-12-10 `BABY_WARMING` with the sensor on says
  WARMING UP, see above).
- The skin probe on the baby follows `sensor_connected`: taped on, or
  blinking red with **CHECK SENSOR** under the baby.
- Manual mode: always the neutral baby, without the probe.
- No heater rod and rays; the heater power is a vertical bargraph
  right of the picture, bright red, with HEATER and the percent under
  it.
- The bottom row: the APGAR clock bottom left, AUTO/MANUAL in the
  middle, SET (setpoint, or the power in manual mode) bottom right.
  The icon column has FAIL, ALARM, SENSOR.
- Not yet checked on the real panel (the `landscape` layout was).

Details, newest first:

## Clock in the corner, red bargraph (2026-12-09)

- The bottom row now runs the full width: the APGAR clock bottom left
  (x 0..149), the mode word AUTO/MANUAL in the middle (x 151..259), SET
  right. The mode word was the icon column's 4th slot; the icon column
  (FAIL, ALARM, SENSOR) now stops above the bottom row.
- The bargraph's lit segments are bright red at any percent (was a
  grey..red..orange scale). With that `heat_color_for_percent()` had no
  user left, so `heat_indicator.c/h` are deleted (see the import steps
  above for the two build lists).
- No API change. Tested: firmware build (376 KB); host test (the mode
  word between the APGAR and SET dividers, the clock bottom left, the
  dividers, nothing of the icon column left in the bottom row, the lit
  segments red at every percent).

## Manual mode: the neutral baby, no probe (2026-12-09)

In manual mode the picture is always the neutral baby without the
probe: `baby` and `sensor_connected` don't change it (no COLD/HOT, no
blinking CHECK SENSOR). Back in auto mode the picture follows them
again. The SENSOR icon still blinks when the sensor is off, in both
modes. No API change (`display.c` only). Tested in the host test:
manual shows it for any `baby`, doesn't blink with the sensor off,
survives a trip to text mode, and auto mode gets the right picture
back.

## Second sketch, with words (2026-12-09)

The pictures are redrawn from Leon's second sketch (cleaner lines,
white background, no emoji), and they say what's wrong:

- `BABY_COLD`: blue skin, **COLD** above the baby.
- `BABY_HOT`: red skin, **HOT** above the baby.
- `sensor_connected` false: **CHECK SENSOR** under the baby, blinking
  with the red probe (and the SENSOR icon).

No API change; the same files as below (`baby.c/h`, `baby_bitmaps.h`
changed). The probe blink now redraws two boxes, the probe's and the
text's: ~14 ms every 500 ms. The pictures are smaller (147 KB), the
demo 376 KB. Tested: firmware build; host test, with checks for the
words (COLD blue and HOT red in the top strip, none on the comfortable
picture; CHECK SENSOR only with the alarm probe, under the probe's
box, and blinking); the C output compared with the Python renderer's
(within one RGB565 step). Not yet checked on the real panel.

## Baby pictures (2026-12-08)

The emoji face is replaced by a picture of the whole baby on its back,
head to the right (the pole side), which fills the middle of the
screen. No API change: `baby` and `sensor_connected` drive it.

- `baby`: `BABY_OK` comfortable (green, smiling), `BABY_COLD` (blue,
  shivering), `BABY_HOT` (red, sweating), `BABY_WARMING` the neutral
  picture (grey, no emoji; it was the cold face before), `BABY_NONE`
  the same neutral picture (it was an empty box before).
- `sensor_connected`: the skin probe on the baby is drawn taped on
  while true; while false, a red probe with a warning triangle blinks
  in step with the SENSOR icon.
- The heater element and its rays above the face are gone (staff read
  the rays as hair). The heater power is a vertical bargraph right of
  the picture, HEATER and the percent under it.
- The APGAR clock is bottom left and SET (the setpoint, or the power in
  manual mode) bottom right, slightly smaller digits than before (48
  px tall instead of 60).

Files:

- **New:** `baby_bitmaps.h` (generated by `art/render_babies.py`).
  **Gone:** `face_bitmaps.h` (and `art/render_faces.py`,
  `art/openmoji_src/`). The `CMakeLists.txt` lists `baby_bitmaps.h`
  instead of `face_bitmaps.h`.
- `heat_indicator.c/h` keep only `heat_color_for_percent()`; the
  element and rays (`heat_indicator_update()`) are gone. (Since
  2026-12-09 the files are gone altogether, see above.)
- Changed: `baby.c/h` (`baby_draw()` takes the top-left corner and a
  probe, no background colour; new `baby_draw_probe()`), `panel.c/h`
  (the panel is two boxes now, `panel_t`), `display.c/h`,
  `panel_bitmaps.h`, `README.md`.

Things to know:

- **Time:** a picture change is ~45 ms of SPI (323x262), estimated, not
  measured; the probe blink ~12 ms every 500 ms while the sensor is
  off. The face change was ~13 ms.
- **Flash:** the artwork is ~363 KB, the demo 396 KB: about the same as
  before (the pictures are run-length encoded).

Tested: the demo builds warning-free (396 KB); the host test passes,
with new checks for the pictures (each state a fresh full draw, every
pixel of the picture drawn, the background colours, `BABY_NONE` =
`BABY_WARMING`), the probe (taped on, blinking when the sensor is off,
back at once), the dividers, where the clock and SET are, the
bargraph filling from the bottom, and a heater change touching only
the heater column. The C decoder's output was compared against the
Python renderer's pictures: equal to within one RGB565 step. **Not yet
checked on the real panel.**

## The landscape branch

This was the `landscape` branch of the ST7796 port of `../st7735`
(as of its commit `a4dd34c`). The portrait version is the tag
`portrait-base` (see its own HANDOFF.md). Landscape adds what was
planned for the display: the **temperature setpoint** and the **heater
power bargraph**, in a panel to the right of the st7735 UI (at 2x).
Nothing has been asked for from the babywarmer side yet; this note is
for when `tft/` switches panels.

## Changes to `warmer_display_state_t`: additive

Two new fields at the end; everything else is as st7735's at
`a4dd34c`. A caller that leaves them zero gets `--.-` as the setpoint,
steady, and keeps compiling.

- **`setpoint_x10`** (`uint16_t`): the setpoint in 0.1 °C (`365` =
  36.5 °C). `0` = none, shows `--.-`. Capped at 99.9.
- **`setpoint_editing`** (`bool`): while true the value blinks on the
  shared 500 ms blink (like the paused APGAR clock). Set it while the
  user is adjusting the setpoint.

The bargraph has no field of its own: it shows `heater_percent` and
`heater_failed`, like the element above the face. `--%` and an empty
bar when the heater failed.

`TEXT_COLS`/`TEXT_ROWS` stay 21x16.

## On the babywarmer side: `/dev/tft/*` for the new fields

The display only gets what `apps/babywarmer/dev/tft.cpp` puts in the
struct, so the two new fields need two new devices there, filled by
`prog/tftwire` like the others. A proposal, following the existing ones
(the names are the babywarmer side's to choose):

| Device | Field | Write | tftwire fills it from |
|---|---|---|---|
| `/dev/tft/setpoint` | `setpoint_x10` | `36.5` (as `/dev/setpoint` prints it, `%.1f`); `none` or `0` = no setpoint (`--.-`). Store `lroundf(v * 10)`. | `/dev/setpoint`, every pass |
| `/dev/tft/setpointedit` | `setpoint_editing` | `on` / `off` (`bool_write`, like `apgar`) | see below |

Where "editing" comes from: `/dev/setpoint` already has an `editing`
flag of its own (a session of UP/DOWN presses, settled `EDIT_SETTLE_MS`,
5 s, after the last change), but it isn't exposed. Two ways:

- `/dev/setpoint/editing` (read-only, `on`/`off`) next to
  `/dev/setpoint/raised`, and tftwire copies it. In manual mode
  `adjust` moves `/dev/percent` instead, which would need the same.
- Or tftwire works it out itself: `on` for a few seconds after the
  value it copies (`/dev/setpoint` in auto, the power in manual)
  changes. No change to `setpoint.cpp` needed.

Nothing else changes for tftwire: in manual mode the SET row shows
`heater_percent`, which `/dev/tft/heater` (from `/dev/heater`) already
fills, and `setpoint_x10` is ignored there. One thing to check: if
`/dev/heater` can differ from `/dev/percent` in manual mode (a limit, a
ramp), the big number shows the heater's actual output, not the value
staff set. If that's wrong, say so: it would need a field of its own.

Two more edits in `dev/tft.cpp`, for the rename (they stop it
compiling otherwise):

- `#include "tft/st7735.h"` becomes `#include "tft/st7796.h"`, and the
  `static_assert` pin check uses `ST7796_SCK_PIN` etc. The pins are
  the same, so `board.h`'s `PIN_TFT_*` don't change.
- Its comments say "ST7735"; the 12 devices become 14.

## Manual mode: heater power instead of the setpoint (2026-12-02)

In manual mode the setpoint isn't relevant, so it isn't shown: the SET
row shows the heater power instead, big (`heater_percent`, `--%` when
failed), and the small percent under HEATER is blank. `setpoint_editing`
blinks it, so set it while staff adjust the power by hand too. No new
field; `setpoint_x10` is simply ignored in manual mode.

## Panel order (2026-12-02)

Heater power on top (the bargraph first, then HEATER and the percent),
the setpoint below it - the first version had them the other way
round. Layout only, no API change.

## Mode word: "MANUAL" in full (2026-12-02)

The mode slot shows **"MANUAL"** instead of "MAN". No API change: `mode`
is still `MODE_AUTO` / `MODE_MANUAL`. The words have their own cell,
62x56 (`MODE_W` x `MODE_H` in `icon_bitmaps.h`), wider than the other
icons, and the same letter size, so "AUTO" is a bit smaller than
before. `icon_man_*` became `icon_manual_*`.

## Wiring: unchanged

Same pins as the ST7735 (spi0, SCK 22, MOSI 23, CS 25, DC 24, RST 21,
LED 20); on the module's header these are CLK, MOS, CS1, DC, RES and
BLK. MIS and PEN are not connected, and CS2 (touch chip select) is tied
to 3.3 V.

## Files

- `st7735.c/h` became **`st7796.c/h`**, and the functions and macros
  were renamed with them (`st7796_fill_rect()`, `ST7796_WIDTH`, ...).
  plan2040's `CMakeLists.txt` has to list `st7796.c` instead of
  `st7735.c`, and `dev/tft.cpp` includes `tft/st7796.h` (see "On the
  babywarmer side" above).
- **New:** `panel.c/h` and `panel_bitmaps.h` (the right-hand panel);
  add `panel.c` to the `CMakeLists.txt` too.
- `heat_color_for_percent()` (`heat_indicator.h`) is now public: the
  bargraph uses the element's colours.
- All the other files have the same names. Changed: `display.c/h`,
  `baby.c/h`, `icons.h`, `heat_indicator.c/h`, `text_console.c/h`,
  `README.md`, and every generated `*_bitmaps.h` plus the
  `art/render_*.py` that make them.

## Things to know

- **Flash:** the artwork is ~365 KB (it was ~80 KB on the ST7735).
- **Time:** a face change takes ~13 ms of SPI, a screen-mode switch
  ~110 ms (a full-screen fill is ~80 ms at 32 MHz). On the ST7735
  everything was under 5 ms. These only happen on state changes; if
  the main loop can't take that, the SPI clock can go up or the
  transfers can move to DMA.
- **Orientation:** `ST7796_MADCTL` 0x28, checked on the panel. If a
  unit is mounted the other way up, 0xE8. See `README.md`.

## Tested

- The demo firmware builds warning-free with the SDK toolchain
  (`gcc-arm-none-eabi-10.3-2021.10`): 396 KB. Its step 2 shows the
  setpoint blinking while "being edited", and step 8 the failed heater's
  `--%` and empty bar.
- The host test (`make -C tests/host check`) passes: all the earlier
  checks at the landscape coordinates, plus: the setpoint (36.5, `--.-`
  for 0 and for a caller that doesn't set it, ` 9.5` without leading
  zero, the 99.9 cap, the editing blink, a change while editing, steady
  again after); "MANUAL" (its bitmap, white, wide, left of the
  divider, the same letter height as "AUTO"); the bargraph (lit
  segments and their colour for 0, 1, 5, 10, 11, 70, 99, 100 and
  150 %, the failed state and back); manual mode (the SET row shows the
  heater power and follows it, blinks while editing, `--%` when failed,
  no small percent, through text mode and back to auto); the panel's
  order; the panel staying right of its divider; and no bitmap off
  screen.
- `/dev/tft/*` above is a proposal only: plan2040 wasn't changed or
  built against this.
- **Checked on the real panel** (2026-12-02): orientation and colours
  are right in landscape (`ST7796_MADCTL` 0x28).
