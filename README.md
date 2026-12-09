# Baby-warmer display on a 4.0" ST7796 (RP2040)

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

The baby-warmer TFT display from [`../st7735`](../st7735), moved to a
bigger panel: the **ZJY400S110TTG01-ST7796**, 4.0", 320x480, ST7796S
controller over SPI. The module also has a touch screen, which is not
used.

Everything is in [`input/`](input/README.md): the driver
(`st7796.c/h`), the display state machine (`display.c/h`, the same API
as the st7735 version, plus the setpoint fields in landscape), the
artwork re-rendered for the bigger screen,
and a demo `main.c`. `tests/host/` runs the display code on a PC against
a framebuffer.

## Orientation

This is the **babies** branch, landscape: 480 pixels wide, 320 tall
(`ST7796_MADCTL` = `0x28` in `input/st7796.h`). The st7735's icon
column at 2× on the left, a picture of the whole baby in the middle
(in place of the emoji face; it says COLD, HOT or CHECK SENSOR when
that applies), a vertical heater bargraph on the right,
and the APGAR clock and the temperature setpoint in a row along the
bottom; see `input/README.md`. The `landscape` branch (the st7735 UI
at 2× with a setpoint and bargraph panel on the right) was checked on
the real panel (2026-12-02): orientation and colours are right; this
layout not yet.

The **portrait** version (320×480, `0x48`, checked on the panel
2026-12-02) is the base, tagged `portrait-base`; `main` is still
portrait.

## Wiring

The same GPIOs as the ST7735 board. Module pins as printed on the
display's header (GND VCC CLK MOS RES DC BLK MIS CS1 CS2 PEN):

| Module pin | RP2040        | Function |
|-----------:|:--------------|:---------|
| GND        | GND           | ground |
| VCC        | 3.3 V         | supply (logic + backlight) |
| CLK        | GPIO 22       | spi0 SCK |
| MOS        | GPIO 23       | spi0 TX (MOSI) |
| RES        | GPIO 21       | reset |
| DC         | GPIO 24       | data/command (a.k.a. A0) |
| BLK        | GPIO 20       | backlight, high = on |
| MIS        | not connected | MISO; nothing is read back |
| CS1        | GPIO 25       | LCD chip select |
| CS2        | 3.3 V         | touch chip select, tied high (touch unused) |
| PEN        | not connected | touch interrupt |

BLK drives an NPN transistor (J3Y, S8050) on the module through 1 kΩ,
so the GPIO only supplies about 2.6 mA. The transistor switches the
backlight LEDs through 10 Ω. At 3.3 V that is roughly 10-30 mA for the
backlight, and a few tens of mA for the whole module. Because the
backlight is transistor-switched, GPIO 20 could dim it with PWM later.

Build, test and details: see [`input/README.md`](input/README.md).

## License

The code is licensed under the [MIT License](LICENSE). The bundled
artwork keeps its own licenses, see "Artwork attribution" in
[`input/README.md`](input/README.md).
