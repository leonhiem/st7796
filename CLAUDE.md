# st7796: the baby-warmer TFT display on a 4.0" ST7796 panel

This is `../st7735` moved to a bigger display: the ZJY400S110TTG01-ST7796
(4.0", 320x480, ST7796S, SPI). The module has a touch screen; it is not
used. Behaviour, API (`display.h`) and wiring are the same as st7735;
only the driver (`st7796.c/h`), the layout and the baked artwork differ.
The portrait layout (320 wide, 480 tall, checked on the real panel) is
the base, tagged `portrait-base`; `main` is portrait. The **`landscape`
branch** (480x320) puts the st7735 UI at 2x on the left and a panel
with the temperature setpoint and a heater bargraph on the right
(`panel.c`); also checked on the real panel. The **`babies` branch**,
from `landscape`, replaces the emoji face with a picture of the whole
baby (`input/art/render_babies.py`, from `input/art/babies/`), the
heater bargraph vertical (bright red) on the right, APGAR, the mode
word and SET along the bottom.
Changes to the shared UI belong on both.
Keep it that way: a change to the UI in `../st7735/input/` should be
brought over here too, scaled (see the top of `input/display.c`: x2.5
in portrait, x2 in landscape).

`input/` is the display driver for the baby warmer. Its consumer would
be `../plan2040/apps/babywarmer/`, which keeps `tft/` as an
**unmodified 1:1 copy** of `input/` (today, of `../st7735/input/`). It
uses only `display.h` (`display_init()`/`display_update()`). Don't edit
plan2040 from here. The reply to the babywarmer side (changed fields and
files, what was tested) goes in `input/HANDOFF.md`. Then commit, because
the babywarmer side records the commit it copies.

The artwork headers (`input/*_bitmaps.h`) are generated: change
`input/art/render_*.py` and rerun them (`cd input/art && python3
render_icons.py`, etc.), don't edit the headers.

## Build (firmware)

The ARM compiler is not on `$PATH`; it lives inside the SDK. This is the
same setup as `../plan2040/README.md`, "Building":

```sh
export PICO_SDK_PATH=/home/leon/pico/pico-sdk
export PICO_TOOLCHAIN_PATH=/home/leon/pico/pico-sdk/toolchain/gcc-arm-none-eabi-10.3-2021.10
export CMAKE_FIND_ROOT_PATH=$PICO_TOOLCHAIN_PATH
export CMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER
export CMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY
export CMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY
cd input && mkdir -p build && cd build && cmake .. && make -j$(nproc)
```

This produces `input/build/warmer_display_demo.uf2`. `APGAR_FAST_DEMO`
is ON in this bench build only (it turns checkpoints into seconds).
Plan2040 builds without it.

## Test (host, no board)

```sh
make -C tests/host check
```

This runs `input/display.c` against `tests/host/fake_st7796.c` (a
framebuffer) and checks pixels. Extend `tests/host/test_display.c` for
every change to `input/`. Do both, the firmware build and the host
test, before handing off.
