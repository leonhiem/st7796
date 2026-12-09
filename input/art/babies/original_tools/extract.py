"""Cut the three babies from the sheet, align them on the body, scale to 320x480 line art."""
import numpy as np
from PIL import Image
from scipy import ndimage as ndi

W, H = 320, 480
src = Image.open("v3/sheet.png").convert("RGBA")
bg = Image.new("RGBA", src.size, (255, 255, 255, 255))
gray = np.asarray(Image.alpha_composite(bg, src).convert("L")).astype(float)
ink = 1.0 - gray / 255.0                                   # 0 = paper, 1 = black

boxes = {"neutral": (139, 978), "unhappy": (1201, 1059), "happy": (1205, 196)}  # top, left of each baby
BH, BW, M = 1040, 702, 30

def crop(top, left, dy=0, dx=0):
    out = np.zeros((BH + 2 * M, BW + 2 * M))
    y0, x0 = top - M + dy, left - M + dx
    out[:] = ink[y0:y0 + BH + 2 * M, x0:x0 + BW + 2 * M]
    return out

ref = crop(*boxes["neutral"])
body = np.ones_like(ref, bool); body[:330, :] = False      # ignore the head/face when aligning
crops = {"neutral": ref}
for k in ("happy", "unhappy"):
    best = None
    for dy in range(-12, 13):
        for dx in range(-12, 13):
            c = crop(*boxes[k], dy, dx)
            sc = (c * ref)[body].sum()
            if best is None or sc > best[0]:
                best = (sc, dy, dx)
    crops[k] = crop(*boxes[k], best[1], best[2])
    overlap = ((crops[k] > .5) & (ref > .5))[body].sum() / (ref > .5)[body].sum()
    print(k, "shift", best[1:], f"body overlap {overlap:.1%}")

scale = min((W - 12) / crops["neutral"].shape[1], (H - 12) / crops["neutral"].shape[0])
for k, c in crops.items():
    im = Image.fromarray((255 - c * 255).clip(0, 255).astype(np.uint8))
    nw, nh = round(c.shape[1] * scale), round(c.shape[0] * scale)
    im = im.resize((nw, nh), Image.LANCZOS)
    canvas = Image.new("L", (W, H), 255)
    canvas.paste(im, ((W - nw) // 2, (H - nh) // 2))
    canvas.save(f"v3/line_{k}.png")
print("scale", round(scale, 3), "-> stroke about", round(10.8 * scale, 1), "px")
