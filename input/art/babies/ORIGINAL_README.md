# Baby-warmer screen graphics — RP2040 + ST7796 (320×480, RGB565)

The baby pictures for the warmer display: four temperature states, plus a skin-probe layer that blinks when the probe is off the skin.

## What's in here

```
assets/png/            source artwork (edit these, then regenerate)
  base_cold.png        unhappy face, blue-ish skin
  base_comfort.png     happy face, normal pink skin
  base_hot.png         unhappy face, red-ish skin
  base_neutral.png     neutral face, normal pink skin (warming up / no valid reading)
                       all: white canvas, white diaper with a few pastel print spots
  overlay_sensor_ok.png     RGBA: probe taped on skin, yellow cable
  overlay_sensor_alarm.png  RGBA: probe red with halo + drawn warning triangle (blinks)
tools/gen_assets.py    PNG -> src/baby_assets.c/.h
tools/art/             scripts that drew the PNGs from the cleaned line art
src/baby_render.c/.h   line-streaming renderer (base RLE + alpha overlay, clip rect)
src/baby_ui.c/.h       state logic: which picture, blink handling
src/baby_assets.c/.h   GENERATED image data (~217 KB, const -> flash)
test/host_test.c       renders every screen on a PC into PPM files
test/host_render_preview.png  output of the host test
```

## Screen logic (`baby_ui`)

| Situation                         | Base frame | Overlay        |
|-----------------------------------|------------|----------------|
| sensor on skin, too cold          | COLD       | SENSOR_OK      |
| sensor on skin, comfortable       | COMFORT    | SENSOR_OK      |
| sensor on skin, too hot           | HOT        | SENSOR_OK      |
| sensor on skin, warming up        | NEUTRAL    | SENSOR_OK      |
| sensor NOT on skin                | NEUTRAL    | SENSOR_ALARM, blinking ~1 Hz |

```c
baby_ui_set(TEMP_COMFORT, true);   // redraws only when something changed
baby_ui_set(TEMP_UNKNOWN, false);  // probe off
// every 500 ms:
baby_ui_tick_500ms();              // repaints only the probe box (219x160)
```

The temperature thresholds are up to the warmer control code. The UI only gets a `baby_temp_t` value.

## Integration

1. Implement three functions in your ST7796 driver (prototypes are in `baby_render.h`):
   - `lcd_set_window(x0,y0,x1,y1)`: CASET/RASET/RAMWR, inclusive coordinates.
   - `lcd_write_pixels(px, n)`: send n RGB565 pixels. DMA is fine. It must wait for the previous transfer before starting a new one, because the renderer alternates between two line buffers.
   - `lcd_wait_idle()`: block until the last transfer is done.
2. Byte order: the ST7796 wants each pixel MSB first. If you use 16-bit SPI frames (`spi_set_format(spi, 16, ...)` plus 16-bit DMA), send the words as they are. If you send bytes, build with `-DBABY_SWAP_BYTES=1`.
3. Use portrait orientation (MADCTL). If red and blue come out swapped, toggle the BGR bit in MADCTL.
4. Add `src/baby_render.c src/baby_ui.c src/baby_assets.c` to the CMake target.

Resource use, measured with clang for cortex-m0plus at -O2:
- Renderer: 1.4 KB code and 1.3 KB RAM (two 320-pixel line buffers). No frame buffer is needed; a full 320×480 one would be 300 KB and doesn't fit in the RP2040's RAM.
- Image data: about 217 KB in flash (const, read through XIP).
- A full-screen redraw sends 153,600 pixels. A blink step sends 35,040.

## Data format (see `tools/gen_assets.py` for details)

- **Base frame:** RLE over uint16 RGB565, with a row index table. Each row decodes to exactly 320 pixels, so any rectangle can be redrawn without touching the rest of the screen.
  - Token header bit15 = 1 means a run: count, then one colour.
  - bit15 = 0 means a literal: count, then that many colours.
- **Overlay:** a bounding box plus row-indexed tokens, using bits 15..14 of the header:
  - `00`: skip (transparent).
  - `01`: opaque colours.
  - `10`: colour and alpha pairs, blended onto the base in RGB565.

## Regenerate after changing artwork

```sh
python3 tools/gen_assets.py          # needs: pip install pillow numpy
cc -O2 -Isrc src/baby_*.c test/host_test.c -o host_test && mkdir -p out && ./host_test out
```

Then compare the PPM files in `out/` against the PNGs.

Artwork pipeline (`tools/art/`, run from a folder that has a `v3/` subfolder holding `sheet.png`):
- `extract.py` cuts the three babies out of `warmer_3babies_7.png`, lines them up on the body and scales them to 320×480.
- `colour.py` fills the skin and diaper and writes `base_*.png`. Skin colours are in the `SKIN` table at the top.
- `sensor3.py` draws the two probe layers. The probe position is set by `PX, PY` and the cable by `CABLE`.

These scripts need scipy and scikit-image. Copy their output PNGs to `assets/png/` and run `gen_assets.py`.

## Notes

- The probe-off picture is only the visual part. A probe-off condition on an infant warmer normally also needs an audible alarm and a safe heater state. Check IEC 60601-2-21 for what your device requires.
