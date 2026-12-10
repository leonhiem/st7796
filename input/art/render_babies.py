#!/usr/bin/env python3
"""
render_babies.py - The baby pictures for the landscape screen: the four
temperature states and the skin-probe layer, turned a quarter turn
clockwise (head to the right, where the warmer's pole is), fitted into
the free middle of the screen, and baked into ../baby_bitmaps.h.

Source: babies/png/ (320x480 portrait, from Leon's second sketch,
2026-12-09; see babies/ORIGINAL_README.md and babies/original_tools/
for how they were drawn). Here, with PIL only:

  base_<state>.png  turned clockwise; "COLD" and "HOT" written upright
                    on the cold and hot pictures (WORDS below).
  probe layers      redrawn here rather than turned, from the same
                    geometry as original_tools/sensor3.py, mapped into
                    the landscape area: so the cable can run on past the
                    picture to the top edge of the screen area, and the
                    alarm's warning sign is drawn upright. The alarm
                    layer also says "CHECK SENSOR", so it blinks with
                    the probe.

The landscape picture (480x320) is scaled to the area's width (ART_W)
and centred in its height (ART_H); the rest of the area is the
picture's own background colour.

Output, same encoding as original_tools/gen_assets.py:
  base frame: row-indexed RLE of RGB565 words, every row decodes to
              exactly ART_W pixels (header bit15=1: run of count + 1
              colour; bit15=0: count literal colours)
  overlay:    a box (x, y, w, h, in area coordinates) + row-indexed
              tokens, header bits 15..14: 00 skip, 01 opaque colours,
              10 colour+alpha pairs; four of them: probe_ok,
              probe_alarm, and two texts in the same place under the
              baby, never shown together: check_sensor (with
              probe_alarm) and warming_up (the warming baby, sensor on)
  out/babies_preview.png - every picture as the area shows it
"""
import math
import os
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "babies", "png")
OUT_H = os.path.join(HERE, "..", "baby_bitmaps.h")
OUTDIR = os.path.join(HERE, "out")

PW, PH = 320, 480                  # source, portrait
LW, LH = PH, PW                    # turned: 480 x 320
ART_W, ART_H = 323, 262            # the screen area (display.c)
SCALE = ART_W / LW
PIC_H = round(LH * SCALE)          # 215
OY = (ART_H - PIC_H) // 2          # picture's top within the area
SS = 4                             # supersampling for the probe layers

STATES = ["cold", "comfort", "hot", "neutral"]

# Words, upright, in area coordinates: (text, centre x, centre y, cap
# height, colour). Placed in the picture's free white space (see
# out/babies_preview.png).
FONT = "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf"
WORDS = {                           # above the baby, right of the cable
    "cold": [("COLD", 212, 22, 26, (30, 90, 200))],
    "hot":  [("HOT", 212, 22, 26, (215, 45, 30))],
}
# Under the baby, so they don't cover COLD/HOT; the two share the place:
# CHECK SENSOR only with the sensor off, WARMING UP only with it on
# (2026-12-10: a text layer, not a picture of its own - memory).
CHECK_SENSOR = ("CHECK SENSOR", 160, 241, 20, (215, 30, 20))
WARMING_UP = ("WARMING UP", 160, 241, 20, (225, 120, 0))


def write(img, text, cx, cy, cap, colour, ss=1):
    """`text` centred on (cx, cy), its capitals `cap` px tall (all in
    img's pixels / ss), drawn ss times bigger. White halo so it reads on
    skin or line work too."""
    from PIL import ImageFont
    probe = ImageFont.truetype(FONT, 100)
    x0, y0, x1, y1 = probe.getbbox("H")
    font = ImageFont.truetype(FONT, round(100 * cap * ss / (y1 - y0)))
    d = ImageDraw.Draw(img)
    x0, y0, x1, y1 = d.textbbox((0, 0), text, font=font)
    org = (cx * ss - (x0 + x1) / 2, cy * ss - (y0 + y1) / 2)
    d.text(org, text, font=font, fill=colour + ((255,) if img.mode == "RGBA" else ()),
           stroke_width=max(1, round(1.5 * ss)),
           stroke_fill=(255, 255, 255) + ((255,) if img.mode == "RGBA" else ()))


def turn_point(x, y):
    """portrait (x, y) -> landscape (x', y'), clockwise: the top goes right"""
    return (PH - 1 - y, x)


def to_area(x, y):
    """landscape (x, y) -> area coordinates (float)"""
    return (x * SCALE, OY + y * SCALE)


def base_picture(state):
    src = Image.open(os.path.join(SRC, f"base_{state}.png")).convert("RGB")
    land = src.rotate(-90, expand=True)              # clockwise
    bg = src.getpixel((PW // 2, 2))
    area = Image.new("RGB", (ART_W, ART_H), bg)
    area.paste(land.resize((ART_W, PIC_H), Image.LANCZOS), (0, OY))
    words = WORDS.get(state, [])
    if not words:
        return area
    # the words on a transparent layer, supersampled, then laid over the
    # picture: the picture's own pixels stay as they are
    layer = Image.new("RGBA", (ART_W * SS, ART_H * SS), (0, 0, 0, 0))
    for w in words:
        write(layer, *w, ss=SS)
    return composite(area, layer.resize((ART_W, ART_H), Image.LANCZOS))


# ---- probe layer, after original_tools/sensor3.py (portrait coordinates)
PX, PY = 178, 212                   # probe centre on the upper abdomen
CABLE = [(PX - 12, PY + 2), (146, 212), (120, 228), (88, 255), (52, 292),
         (20, 318), (-12, 332), (-60, 350)]   # last: on past the picture's edge


def catmull_rom(pts, n=80):
    out = []
    p = [pts[0]] + pts + [pts[-1]]
    for i in range(1, len(p) - 2):
        m = n // (len(p) - 3)
        for t in (j / m for j in range(m)):
            t2, t3 = t * t, t * t * t
            out.append(tuple(0.5 * ((2 * p[i][k]) + (-p[i - 1][k] + p[i + 1][k]) * t +
                       (2 * p[i - 1][k] - 5 * p[i][k] + 4 * p[i + 1][k] - p[i + 2][k]) * t2 +
                       (-p[i - 1][k] + 3 * p[i][k] - 3 * p[i + 1][k] + p[i + 2][k]) * t3)
                       for k in (0, 1)))
    out.append(pts[-1])
    return out


def A(x, y):
    """portrait point -> supersampled area point"""
    ax, ay = to_area(*turn_point(x, y))
    return (ax * SS, ay * SS)


def box(x0, y0, x1, y1):
    """portrait rectangle -> supersampled area rectangle (x0 < x1, y0 < y1)"""
    (ax0, ay0), (ax1, ay1) = A(x0, y0), A(x1, y1)
    return [min(ax0, ax1), min(ay0, ay1), max(ax0, ax1), max(ay0, ay1)]


def circle(cx, cy, r):
    ax, ay = A(cx, cy)
    rr = r * SCALE * SS
    return [ax - rr, ay - rr, ax + rr, ay + rr]


def px(v):
    """a portrait length in supersampled area px"""
    return max(1, int(round(v * SCALE * SS)))


def probe_layer(alarm):
    size = (ART_W * SS, ART_H * SS)
    L = Image.new("RGBA", size, (0, 0, 0, 0))
    outline = (30, 30, 30, 255)
    cable_c = (235, 90, 40, 255) if alarm else (245, 205, 70, 255)
    disc_c = (240, 80, 60, 255) if alarm else (205, 210, 218, 255)

    if alarm:   # soft red halo around the probe
        halo = Image.new("RGBA", size, (0, 0, 0, 0))
        ImageDraw.Draw(halo).ellipse(circle(PX, PY, 30), fill=(255, 40, 30, 150))
        L = Image.alpha_composite(L, halo.filter(ImageFilter.GaussianBlur(7 * SCALE * SS)))
    d = ImageDraw.Draw(L)

    flat = [c for p in catmull_rom(CABLE) for c in A(*p)]
    d.line(flat, fill=outline, width=px(7), joint="curve")
    d.line(flat, fill=cable_c, width=px(4), joint="curve")
    d.rounded_rectangle(box(PX - 24, PY - 3, PX - 10, PY + 6), radius=px(2),
                        fill=(80, 80, 80, 255), outline=outline, width=px(1.5))

    if not alarm:   # translucent tape holding the probe on the skin
        tape = Image.new("RGBA", size, (0, 0, 0, 0))
        ImageDraw.Draw(tape).rounded_rectangle(box(PX - 20, PY - 15, PX + 20, PY + 15), radius=px(5),
                                               fill=(255, 250, 235, 150), outline=(150, 140, 120, 200),
                                               width=px(1.5))
        tape = tape.rotate(-15, center=A(PX, PY), resample=Image.BICUBIC)

    d.ellipse(circle(PX, PY, 10), fill=disc_c, outline=outline, width=px(2))
    d.ellipse(circle(PX, PY, 5), fill=(150, 155, 165, 255) if not alarm else (180, 30, 30, 255))
    d.ellipse(box(PX - 7, PY - 7, PX - 2, PY - 3), fill=(255, 255, 255, 200))

    if not alarm:
        L = Image.alpha_composite(L, tape)
    else:           # upright warning triangle, as sensor3.py's
        cx, cy = A(PX + 21, PY - 22)
        r = 11 * SS                 # ~22 px wide on screen
        tri = lambda r: [(cx, cy - r), (cx - r * 1.05, cy + r * 0.85), (cx + r * 1.05, cy + r * 0.85)]
        d.polygon(tri(r + 1.6 * SS), fill=(40, 26, 0, 255))      # dark rim
        d.polygon(tri(r), fill=(255, 204, 0, 255))
        d.rectangle([cx - 1.3 * SS, cy - r * 0.45, cx + 1.3 * SS, cy + r * 0.3], fill=(40, 26, 0, 255))
        d.ellipse([cx - 1.6 * SS, cy + r * 0.48, cx + 1.6 * SS, cy + r * 0.48 + 3.2 * SS], fill=(40, 26, 0, 255))
    return L.resize((ART_W, ART_H), Image.LANCZOS)


def text_layer(words):
    """One text (CHECK SENSOR, WARMING UP) as its own layer and box, so
    the blink redraws the probe's box and the text's, not one box round
    both."""
    L = Image.new("RGBA", (ART_W * SS, ART_H * SS), (0, 0, 0, 0))
    write(L, *words, ss=SS)
    return L.resize((ART_W, ART_H), Image.LANCZOS)


# ---- encoding (as original_tools/gen_assets.py)
def rgb565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def rle_row(row):
    out, i, n = [], 0, len(row)
    while i < n:
        j = i
        while j + 1 < n and row[j + 1] == row[i] and j + 1 - i < 0x7FFF:
            j += 1
        if j - i + 1 >= 3:
            out += [0x8000 | (j - i + 1), row[i]]
            i = j + 1
            continue
        k = i
        while k < n and k - i < 0x7FFF:
            if k + 2 < n and row[k] == row[k + 1] == row[k + 2]:
                break
            k += 1
        out += [k - i] + row[i:k]
        i = k
    return out


def encode_base(img):
    pix = [rgb565(*p) for p in img.getdata()]
    data, rows = [], []
    for y in range(ART_H):
        rows.append(len(data))
        data += rle_row(pix[y * ART_W:(y + 1) * ART_W])
    return data, rows


def encode_overlay(layer, cut=8):
    W = layer.width
    pix = list(layer.getdata())
    col = [rgb565(r, g, b) for (r, g, b, _) in pix]
    alpha = [0 if a < cut else (255 if a > 255 - cut else a) for (_, _, _, a) in pix]
    x0, y0, x1, y1 = Image.frombytes("L", layer.size, bytes(alpha)).getbbox()
    kind = lambda v: 0 if v == 0 else (1 if v == 255 else 2)
    data, rows = [], []
    for y in range(y0, y1):
        rows.append(len(data))
        x = x0
        while x < x1:
            k, e = kind(alpha[y * W + x]), x
            while e < x1 and e - x < 0x3FFF and kind(alpha[y * W + e]) == k:
                e += 1
            data.append((k << 14) | (e - x))
            if k == 1:
                data += col[y * W + x:y * W + e]
            elif k == 2:
                for xx in range(x, e):
                    data += [col[y * W + xx], alpha[y * W + xx]]
            x = e
    return dict(x=x0, y=y0, w=x1 - x0, h=y1 - y0, data=data, rows=rows)


def c_array(ctype, name, vals, fmt="0x{:04X}", per=12):
    lines = ["    " + ",".join(fmt.format(v) for v in vals[i:i + per]) + ","
             for i in range(0, len(vals), per)]
    return f"static const {ctype} {name}[{len(vals)}] = {{\n" + "\n".join(lines) + "\n};\n"


def composite(base, layer):
    return Image.alpha_composite(base.convert("RGBA"), layer).convert("RGB")


def main():
    os.makedirs(OUTDIR, exist_ok=True)
    bases = {s: base_picture(s) for s in STATES}
    layers = {"probe_ok": probe_layer(False), "probe_alarm": probe_layer(True),
              "check_sensor": text_layer(CHECK_SENSOR), "warming_up": text_layer(WARMING_UP)}

    out = ["#ifndef BABY_BITMAPS_H", "#define BABY_BITMAPS_H", "",
           "#include <stdint.h>", "",
           "/* Auto-generated by input/art/render_babies.py - do not edit by hand. */", "",
           f"#define BABY_ART_W {ART_W}", f"#define BABY_ART_H {ART_H}", ""]
    total = 0
    for s in STATES:
        data, rows = encode_base(bases[s])
        out += [c_array("uint16_t", f"baby_{s}_data", data),
                c_array("uint32_t", f"baby_{s}_rows", rows, fmt="{}")]
        total += 2 * len(data) + 4 * len(rows)
        print(f"base {s:8} {(2 * len(data) + 4 * len(rows)) / 1024:6.1f} KB")
    for name, layer in layers.items():
        o = encode_overlay(layer)
        up = name.upper()
        out += [f"#define BABY_{up}_X {o['x']}", f"#define BABY_{up}_Y {o['y']}",
                f"#define BABY_{up}_W {o['w']}", f"#define BABY_{up}_H {o['h']}", "",
                c_array("uint16_t", f"baby_{name}_data", o["data"]),
                c_array("uint32_t", f"baby_{name}_rows", o["rows"], fmt="{}")]
        total += 2 * len(o["data"]) + 4 * len(o["rows"])
        print(f"{name:13} {(2 * len(o['data']) + 4 * len(o['rows'])) / 1024:6.1f} KB  "
              f"box {o['x']},{o['y']} {o['w']}x{o['h']}")
    out += ["#endif /* BABY_BITMAPS_H */", ""]
    with open(OUT_H, "w") as f:
        f.write("\n".join(out))
    print(f"total {total / 1024:.1f} KB -> {os.path.abspath(OUT_H)}")

    shots = [composite(bases[s], layers["probe_ok"]) for s in STATES]
    shots += [composite(composite(bases["neutral"], layers["probe_ok"]), layers["warming_up"]),
              composite(composite(bases["neutral"], layers["probe_alarm"]), layers["check_sensor"]),
              bases["neutral"]]
    rows = (len(shots) + 2) // 3
    sheet = Image.new("RGB", (3 * (ART_W + 8) + 8, rows * (ART_H + 8) + 8), (60, 60, 60))
    for i, im in enumerate(shots):
        sheet.paste(im, (8 + (i % 3) * (ART_W + 8), 8 + (i // 3) * (ART_H + 8)))
    sheet.save(os.path.join(OUTDIR, "babies_preview.png"))
    print(f"preview: {os.path.join(OUTDIR, 'babies_preview.png')}")


if __name__ == "__main__":
    main()
