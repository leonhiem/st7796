"""Skin-temperature probe overlay layer (RGBA, 320x480) + composites and blink demo."""
import math, numpy as np
from PIL import Image, ImageDraw, ImageFilter
import sys
sys.path.insert(0, "/home/claude")
from states2 import render, emoji, S, W, H

PX, PY = 186, 205                    # probe centre on upper abdomen
CABLE = [(PX - 12, PY + 2), (150, 200), (118, 222), (80, 262), (45, 300), (15, 322), (-10, 335)]

def bezier_path(pts, n=80):
    """Catmull-Rom through the control points -> smooth polyline."""
    out = []
    p = [pts[0]] + pts + [pts[-1]]
    for i in range(1, len(p) - 2):
        for t in np.linspace(0, 1, n // (len(p) - 3), endpoint=False):
            t2, t3 = t * t, t * t * t
            out.append(tuple(0.5 * ((2 * p[i][k]) + (-p[i-1][k] + p[i+1][k]) * t +
                     (2 * p[i-1][k] - 5 * p[i][k] + 4 * p[i+1][k] - p[i+2][k]) * t2 +
                     (-p[i-1][k] + 3 * p[i][k] - 3 * p[i+1][k] + p[i+2][k]) * t3) for k in (0, 1)))
    out.append(pts[-1])
    return out

def sensor_layer(alarm=False):
    L = Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(L)
    P = lambda *v: [x * S for x in v]
    path = bezier_path(CABLE)
    flat = [c * S for xy in path for c in xy]

    outline = (30, 30, 30, 255)
    cable_c = (235, 90, 40, 255) if alarm else (245, 205, 70, 255)     # neonatal probes are often yellow
    disc_c  = (240, 80, 60, 255) if alarm else (205, 210, 218, 255)

    if alarm:  # soft red halo around the probe
        halo = Image.new("RGBA", L.size, (0, 0, 0, 0))
        ImageDraw.Draw(halo).ellipse(P(PX - 30, PY - 30, PX + 30, PY + 30), fill=(255, 40, 30, 150))
        L = Image.alpha_composite(L, halo.filter(ImageFilter.GaussianBlur(7 * S)))
        d = ImageDraw.Draw(L)

    # cable: dark outline then coloured core
    d.line(flat, fill=outline, width=int(7 * S), joint="curve")
    d.line(flat, fill=cable_c, width=int(4 * S), joint="curve")
    # strain-relief sleeve where the cable leaves the disc
    d.rounded_rectangle(P(PX - 24, PY - 3, PX - 10, PY + 6), radius=2 * S, fill=(80, 80, 80, 255), outline=outline, width=int(1.5 * S))

    if not alarm:
        # translucent tape patch holding the probe on the skin
        tape = Image.new("RGBA", L.size, (0, 0, 0, 0))
        td = ImageDraw.Draw(tape)
        td.rounded_rectangle(P(PX - 20, PY - 15, PX + 20, PY + 15), radius=5 * S, fill=(255, 250, 235, 150), outline=(150, 140, 120, 200), width=int(1.5 * S))
        tape = tape.rotate(-15, center=(PX * S, PY * S), resample=Image.BICUBIC)

    # metal sensor disc with highlight
    d.ellipse(P(PX - 10, PY - 10, PX + 10, PY + 10), fill=disc_c, outline=outline, width=int(2 * S))
    d.ellipse(P(PX - 5, PY - 5, PX + 5, PY + 5), fill=(150, 155, 165, 255) if not alarm else (180, 30, 30, 255))
    d.ellipse(P(PX - 7, PY - 7, PX - 2, PY - 3), fill=(255, 255, 255, 200))

    if not alarm:
        L = Image.alpha_composite(L, tape)
    else:
        emoji(L, "⚠️", PX + 20, PY - 24, 26)
    return L.resize((W, H), Image.LANCZOS)

def composite(state, layer):
    base = render(state).convert("RGBA")
    return Image.alpha_composite(base, layer).convert("RGB")

if __name__ == "__main__":
    ok, al = sensor_layer(False), sensor_layer(True)
    ok.save("baby2v/layer_sensor_ok_rgba.png"); al.save("baby2v/layer_sensor_alarm_rgba.png")
    for L, nm in ((ok, "ok"), (al, "alarm")):
        print(nm, "bbox", L.getbbox())

    frames = {
        "comfort_sensor_ok": composite("comfort", ok),
        "neutral_alarm_on":  composite("neutral", al),
        "neutral_alarm_off": render("neutral"),
    }
    for k, v in frames.items(): v.save(f"baby2v/{k}_320x480.png")

    from PIL import ImageDraw as D
    sheet = Image.new("RGB", (W * 3 + 40, H + 40), (60, 60, 60))
    dd = D.Draw(sheet)
    labels = ["SENSOR ON SKIN (comfortable)", "SENSOR OFF - blink ON", "SENSOR OFF - blink OFF"]
    for i, (k, v) in enumerate(frames.items()):
        x = 10 + i * (W + 10)
        sheet.paste(v, (x, 30)); dd.text((x + 4, 10), labels[i], fill=(255, 255, 255))
    sheet.save("baby2v/sensor_overview.png")

    # blink demo GIF (~1 Hz)
    g = [frames["neutral_alarm_on"], frames["neutral_alarm_off"]]
    g[0].save("baby2v/sensor_alarm_blink.gif", save_all=True, append_images=g[1:], duration=500, loop=0)
