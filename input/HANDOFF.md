# Handoff to babywarmer (plan2040): the ST7796 display, landscape

This is the `landscape` branch of the ST7796 port of `../st7735`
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
