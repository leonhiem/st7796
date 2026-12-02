# Handoff to babywarmer (plan2040): the ST7796 display

This repo is `../st7735` (as of its commit `a4dd34c`, "TFT mode icon:
MAN in white") moved to a 4.0" 320x480 panel, the
ZJY400S110TTG01-ST7796. Nothing has been asked for from the
babywarmer side yet; this note is for when `tft/` switches panels.

## API: unchanged

`display.h` is the same as st7735's at `a4dd34c`: `display_init()`,
`display_update(&state, now_ms)`, and `warmer_display_state_t` with the
same fields and values. `TEXT_COLS`/`TEXT_ROWS` stay 21x16, so
`text.line` is the same size. Code that fills the struct needs no change.

## Wiring: unchanged

Same pins as the ST7735 (spi0, SCK 22, MOSI 23, CS 25, DC 24, RST 21,
LED 20); on the module's header these are CLK, MOS, CS1, DC, RES and
BLK. MIS and PEN are not connected, and CS2 (touch chip select) is tied
to 3.3 V.

## Files

- `st7735.c/h` became **`st7796.c/h`**, and the functions and macros
  were renamed with them (`st7796_fill_rect()`, `ST7796_WIDTH`, ...).
  plan2040's `CMakeLists.txt` has to list `st7796.c` instead of
  `st7735.c`. Code outside `tft/` that calls `st7735_*` directly (it
  shouldn't, `display.h` is the interface) would have to follow.
- **`apps/babywarmer/dev/tft.cpp` stops compiling** until it follows
  the rename: it includes `tft/st7735.h` and checks the pins with a
  `static_assert` on `ST7735_SCK_PIN` etc. Make that
  `#include "tft/st7796.h"` and `ST7796_SCK_PIN`, `ST7796_MOSI_PIN`,
  `ST7796_CS_PIN`, `ST7796_DC_PIN`, `ST7796_RST_PIN`, `ST7796_LED_PIN`.
  The pins are the same, so `board.h`'s `PIN_TFT_*` don't change. Its
  comments say "ST7735" too. The `/dev/tft/*` devices themselves need
  no change: the API is the same. (Read from plan2040, not changed
  there.)
- `st7796_set_addr_window()` takes `uint16_t` coordinates (480 doesn't
  fit in a byte).
- All the other files have the same names. These changed: `display.c/h`
  (layout), `baby.c/h`, `icons.h`, `heat_indicator.c`,
  `text_console.c/h`, `README.md`, and every generated `*_bitmaps.h`
  plus the `art/render_*.py` that make them.

## Things to know

- **Flash:** the artwork is now ~430 KB (it was ~80 KB). Check that
  plan2040's image still fits next to everything else.
- **Time:** a face change takes ~20 ms of SPI, a screen-mode switch
  ~115 ms (a full-screen fill is ~80 ms at 32 MHz). On the ST7735
  everything was under 5 ms. These only happen on state changes, but
  if the main loop can't take that, say so: the SPI clock can go up,
  or the transfers can move to DMA.
- **Panel options:** if the picture is mirrored, upside down, has red
  and blue swapped or is inverted, it's `ST7796_MADCTL` /
  `ST7796_INVERT` in `st7796.h`. See `README.md`.

## Tested

- The demo firmware builds warning-free with the SDK toolchain
  (`gcc-arm-none-eabi-10.3-2021.10`): 461 KB.
- The host test (`make -C tests/host check`) passes: all of st7735's
  checks at the new coordinates, plus no bitmap ever (partly) off
  screen, the text grid centred (origin 34,80), and a heater change from
  100 % to failed leaving no stale ray pixels.
- **Checked on the real panel** (2026-12-02): the demo runs, colours
  and orientation (portrait, `ST7796_MADCTL` 0x48, no inversion) are
  right, and it looks like the ST7735 version, larger. The init
  sequence is the usual one for these ST7796S modules (no datasheet
  for this exact part was found), and it works.
