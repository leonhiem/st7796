"""Skin-temperature probe overlay layers (RGBA 320x480): normal (taped on skin) and alarm (probe off)."""
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

S, W, H = 4, 320, 480
PX, PY = 178, 212                    # probe centre on the upper abdomen
CABLE = [(PX - 12, PY + 2), (146, 212), (120, 228), (88, 255), (52, 292), (20, 318), (-12, 332)]

def spline(pts, n=90):
    """Catmull-Rom through the control points."""
    p = [pts[0]] + pts + [pts[-1]]
    out = []
    for i in range(1, len(p) - 2):
        for t in np.linspace(0, 1, n // (len(p) - 3), endpoint=False):
            t2, t3 = t * t, t * t * t
            out.append(tuple(0.5 * (2 * p[i][k] + (-p[i-1][k] + p[i+1][k]) * t
                       + (2 * p[i-1][k] - 5 * p[i][k] + 4 * p[i+1][k] - p[i+2][k]) * t2
                       + (-p[i-1][k] + 3 * p[i][k] - 3 * p[i+1][k] + p[i+2][k]) * t3) for k in (0, 1)))
    return out + [pts[-1]]

def P(*v): return [x * S for x in v]

def warning_triangle(d, cx, cy, size):
    h = size * 0.87
    pts = P(cx, cy - h / 2, cx + size / 2, cy + h / 2, cx - size / 2, cy + h / 2)
    d.polygon(pts, fill=(255, 200, 0, 255))
    d.line(pts + pts[:2], fill=(30, 30, 30, 255), width=int(2 * S), joint="curve")
    d.rounded_rectangle(P(cx - 1.3, cy - h * 0.2, cx + 1.3, cy + h * 0.18), radius=S, fill=(30, 30, 30, 255))
    d.ellipse(P(cx - 1.6, cy + h * 0.26, cx + 1.6, cy + h * 0.38), fill=(30, 30, 30, 255))

def sensor_layer(alarm=False):
    L = Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0))
    if alarm:   # soft red halo
        halo = Image.new("RGBA", L.size, (0, 0, 0, 0))
        ImageDraw.Draw(halo).ellipse(P(PX - 30, PY - 30, PX + 30, PY + 30), fill=(255, 40, 30, 150))
        L = Image.alpha_composite(L, halo.filter(ImageFilter.GaussianBlur(7 * S)))
    d = ImageDraw.Draw(L)
    outline = (30, 30, 30, 255)
    cable_c = (235, 90, 40, 255) if alarm else (245, 205, 70, 255)
    disc_c = (240, 80, 60, 255) if alarm else (205, 210, 218, 255)

    flat = [c * S for xy in spline(CABLE) for c in xy]
    d.line(flat, fill=outline, width=int(7 * S), joint="curve")
    d.line(flat, fill=cable_c, width=int(4 * S), joint="curve")
    d.rounded_rectangle(P(PX - 24, PY - 3, PX - 10, PY + 6), radius=2 * S, fill=(80, 80, 80, 255), outline=outline, width=int(1.5 * S))

    d.ellipse(P(PX - 10, PY - 10, PX + 10, PY + 10), fill=disc_c, outline=outline, width=int(2 * S))
    d.ellipse(P(PX - 5, PY - 5, PX + 5, PY + 5), fill=(180, 30, 30, 255) if alarm else (150, 155, 165, 255))
    d.ellipse(P(PX - 7, PY - 7, PX - 2, PY - 3), fill=(255, 255, 255, 200))

    if alarm:
        warning_triangle(d, PX + 21, PY - 22, 22)
    else:       # translucent tape over the probe
        tape = Image.new("RGBA", L.size, (0, 0, 0, 0))
        ImageDraw.Draw(tape).rounded_rectangle(P(PX - 20, PY - 15, PX + 20, PY + 15), radius=5 * S,
                                               fill=(255, 250, 235, 150), outline=(150, 140, 120, 200), width=int(1.5 * S))
        L = Image.alpha_composite(L, tape.rotate(-15, center=(PX * S, PY * S), resample=Image.BICUBIC))
    return L.resize((W, H), Image.LANCZOS)

if __name__ == "__main__":
    ok, al = sensor_layer(False), sensor_layer(True)
    ok.save("v3/overlay_sensor_ok.png"); al.save("v3/overlay_sensor_alarm.png")
    from PIL import ImageDraw as D
    combos = [("cold", ok, "COLD + sensor"), ("comfort", ok, "COMFORT + sensor"), ("hot", ok, "HOT + sensor"),
              ("neutral", ok, "NEUTRAL + sensor"), ("neutral", al, "PROBE OFF - blink on"), ("neutral", None, "PROBE OFF - blink off")]
    sheet = Image.new("RGB", (6 * (W + 10) + 10, H + 40), (60, 60, 60))
    dd = D.Draw(sheet)
    for i, (b, o, lb) in enumerate(combos):
        im = Image.open(f"v3/base_{b}.png").convert("RGBA")
        if o is not None: im = Image.alpha_composite(im, o)
        sheet.paste(im.convert("RGB"), (10 + i * (W + 10), 30)); dd.text((14 + i * (W + 10), 10), lb, fill="white")
    sheet.save("v3/all_screens_v3.png")
    frames = [Image.alpha_composite(Image.open("v3/base_neutral.png").convert("RGBA"), al).convert("RGB"),
              Image.open("v3/base_neutral.png").convert("RGB")]
    frames[0].save("v3/probe_off_blink.gif", save_all=True, append_images=frames[1:], duration=500, loop=0)
