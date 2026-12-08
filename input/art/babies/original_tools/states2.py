"""Colour/emoji temperature states from Leon's new line art (320x480, ST7796)."""
import math, numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from scipy import ndimage as ndi
from skimage.morphology import disk, dilation

S = 4
W, H = 320, 480
EMOJI = ImageFont.truetype("/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf", 109)

def load_line(name):
    return np.asarray(Image.open(f"{name}_clean_320x480.png").convert("L")) < 128

def regions(base):
    lab, n = ndi.label(~dilation(base, disk(3)))
    bg = lab[0, 0]
    grow = lambda m: dilation(m, disk(4)) & ~base
    dl = lab[300, 168]
    diaper = lab == dl
    # diaper tabs: small closed loops inside the diaper band
    for i in range(1, n + 1):
        if i in (bg, dl): continue
        m = lab == i
        ys, xs = np.nonzero(m)
        if len(ys) < 250 and 265 < ys.mean() < 320:
            diaper |= m
    inside = (lab != bg) & (lab != 0)
    return grow(inside & ~diaper), grow(diaper)

def up(mask, blur=1.2):
    im = Image.fromarray((mask * 255).astype(np.uint8)).resize((W * S, H * S), Image.BILINEAR)
    return im.filter(ImageFilter.GaussianBlur(blur * S / 2))

def P(*xy): return [v * S for v in xy]

def emoji(img, ch, x, y, size, angle=0):
    """Paste a colour emoji centred at (x, y), size in display px."""
    t = Image.new("RGBA", (160, 160), (0, 0, 0, 0))
    ImageDraw.Draw(t).text((8, 8), ch, font=EMOJI, embedded_color=True)
    t = t.crop(t.getbbox())
    if angle: t = t.rotate(angle, resample=Image.BICUBIC, expand=True)
    k = size * S / max(t.size)
    t = t.resize((max(1, int(t.width * k)), max(1, int(t.height * k))), Image.LANCZOS)
    img.paste(t, (int(x * S - t.width / 2), int(y * S - t.height / 2)), t)

CHEEKS = [(136, 97), (194, 97)]

def render(state):
    face = {"cold": "baby_unhappy", "hot": "baby_unhappy", "comfort": "baby_happy", "neutral": "baby_neutral"}[state]
    base = load_line(face)
    skin, diaper = regions(base)
    pal = {
        "cold":    dict(skin=(200, 222, 246), diaper=(236, 243, 252), bg=(222, 236, 252)),
        "hot":     dict(skin=(255, 190, 165), diaper=(255, 244, 236), bg=(255, 232, 220)),
        "comfort": dict(skin=(255, 224, 196), diaper=(255, 255, 255), bg=(236, 248, 234)),
        "neutral": dict(skin=(250, 230, 212), diaper=(255, 255, 255), bg=(242, 242, 242)),
    }[state]
    img = Image.new("RGB", (W * S, H * S), pal["bg"])
    img.paste(Image.new("RGB", img.size, pal["skin"]), mask=up(skin))
    img.paste(Image.new("RGB", img.size, pal["diaper"]), mask=up(diaper))
    d = ImageDraw.Draw(img)
    ink = (20, 20, 20)

    if state == "comfort":
        for cx, cy in CHEEKS:
            d.ellipse(P(cx - 9, cy - 5, cx + 9, cy + 5), fill=(250, 160, 160))
        emoji(img, "😊", 32, 30, 42)
        emoji(img, "💕", 282, 34, 34)
        emoji(img, "✨", 250, 220, 24)
        emoji(img, "✨", 60, 235, 20)

    elif state == "cold":
        for cx, cy in CHEEKS:
            d.ellipse(P(cx - 8, cy - 4, cx + 8, cy + 4), fill=(165, 190, 235))
        # vibrating ghost outline
        ghost = Image.new("RGB", img.size, (120, 160, 225))
        for dx in (-3, 3):
            img.paste(ghost, mask=up(np.roll(base, dx, axis=1), 0.6).point(lambda v: v * 0.55))
        cold_ink = (40, 70, 140)
        def marks(x, y, sgn, r=13):
            for k in range(3):
                rr = r + k * 7
                a0, a1 = ((-40, 40) if sgn > 0 else (140, 220))
                d.arc(P(x - rr, y - rr, x + rr, y + rr), a0, a1, fill=cold_ink, width=int(2.5 * S))
        for m in [(222, 70, 1), (118, 70, -1), (262, 215, 1), (58, 215, -1), (290, 370, 1), (30, 370, -1)]:
            marks(*m)
        emoji(img, "🥶", 32, 30, 42)
        emoji(img, "❄️", 285, 32, 30)
        emoji(img, "❄️", 290, 450, 22, 20)
        emoji(img, "❄️", 26, 455, 26, -15)

    elif state == "hot":
        for cx, cy in CHEEKS:
            d.ellipse(P(cx - 11, cy - 6, cx + 11, cy + 6), fill=(240, 95, 85))
        hot_ink = (215, 60, 40)
        for x0 in (45, 280):
            pts = []
            for j in range(13):
                t = j / 12
                pts += [x0 + 6 * math.sin(t * 2 * math.pi * 2), 235 + t * 60]
            d.line(P(*pts), fill=hot_ink, width=int(3 * S), joint="curve")
        emoji(img, "🥵", 32, 30, 42)
        emoji(img, "☀️", 285, 32, 34)
        emoji(img, "💦", 232, 40, 26, -10)
        emoji(img, "💦", 102, 48, 22, 15)
        emoji(img, "🔥", 290, 450, 24)
        emoji(img, "🔥", 28, 452, 24)

    img.paste(Image.new("RGB", img.size, ink), mask=up(base, 0.6))
    return img.resize((W, H), Image.LANCZOS)

if __name__ == "__main__":
    order = [("cold", "TOO COLD"), ("comfort", "COMFORTABLE"), ("hot", "TOO HOT"), ("neutral", "NEUTRAL / WARMING UP")]
    sheet = Image.new("RGB", (W * 4 + 50, H + 40), (60, 60, 60))
    dd = ImageDraw.Draw(sheet)
    for i, (st, label) in enumerate(order):
        im = render(st)
        im.save(f"state_{st}_320x480.png")
        x = 10 + i * (W + 10)
        sheet.paste(im, (x, 30))
        dd.text((x + 4, 10), label, fill=(255, 255, 255))
    sheet.save("states_overview.png")
