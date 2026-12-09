"""Colour the v3 babies: white canvas, white diaper with a few pastel spots, skin by temperature."""
import numpy as np
from PIL import Image
from scipy import ndimage as ndi
from skimage.morphology import disk, dilation

W, H = 320, 480
SKIN = {"neutral": (252, 208, 196), "comfort": (252, 208, 196),
        "cold": (190, 214, 245), "hot": (246, 150, 128)}
FACE = {"neutral": "neutral", "comfort": "happy", "cold": "unhappy", "hot": "unhappy"}

L = {k: np.asarray(Image.open(f"v3/line_{k}.png")).astype(float) / 255 for k in ("neutral", "happy", "unhappy")}
# bridge the pinch where diaper and right-leg lines only just touch
_Y, _X = np.mgrid[0:H, 0:W]
_dot = np.clip(np.sqrt((_Y - 296.5) ** 2 + (_X - 215.5) ** 2) - 2.2, 0, 1)
for _k in L: L[_k] = np.minimum(L[_k], _dot)
ink = L["neutral"] < 0.5

# region map from the shared body
lab, n = ndi.label(~dilation(ink, disk(2)))
BG = lab[0, 0]
sizes = ndi.sum(np.ones_like(lab), lab, range(n + 1))
# diaper = the largest region in the diaper band; tabs = small regions inside that band
DIAPER = lab[300, 165]                     # centre of the diaper
ys, xs = np.nonzero(lab == DIAPER)
dy0, dy1, dx0, dx1 = ys.min(), ys.max(), xs.min(), xs.max()
kind = np.zeros_like(lab)                  # 0 bg, 1 skin, 2 diaper
for i in range(1, n + 1):
    if i == BG: continue
    m = lab == i
    yy, xx = np.nonzero(m)
    in_diaper_box = dy0 - 5 <= yy.mean() <= dy1 and dx0 - 5 <= xx.mean() <= dx1 + 5 and sizes[i] < 400
    kind[m] = 2 if (i == DIAPER or in_diaper_box) else 1
# give line pixels the class of the nearest filled pixel (so anti-aliased edges blend correctly)
unl = (lab == 0)
_, (iy, ix) = ndi.distance_transform_edt(unl, return_indices=True)
kind = kind[iy, ix]
print("diaper box", (dx0, dy0, dx1, dy1), "skin px", (kind == 1).sum(), "diaper px", (kind == 2).sum())

# a few pastel print spots on the diaper, well away from the lines
rng = np.random.default_rng(7)
safe = (lab == DIAPER) & (ndi.distance_transform_edt(lab == DIAPER) > 7)
spots = []
PASTEL = [(160, 200, 240), (250, 222, 130), (165, 220, 195)]
yy, xx = np.nonzero(safe)
order = rng.permutation(len(yy))
for idx in order:
    y, x = yy[idx], xx[idx]
    if all((y - sy) ** 2 + (x - sx) ** 2 > 26 ** 2 for sy, sx, _ in spots):
        spots.append((y, x, PASTEL[len(spots) % 3]))
    if len(spots) == 6: break

def render(state):
    rgb = np.full((H, W, 3), 255.0)
    rgb[kind == 1] = SKIN[state]
    Y, X = np.mgrid[0:H, 0:W]
    for sy, sx, c in spots:
        d = np.sqrt((Y - sy) ** 2 + (X - sx) ** 2)
        a = np.clip(4.5 - d, 0, 1)[..., None]          # soft-edged dot, r ~4 px
        rgb = rgb * (1 - a) + np.array(c) * a
    line = L[FACE[state]][..., None]
    rgb = rgb * line                                   # black lines, anti-aliased
    return Image.fromarray(rgb.clip(0, 255).astype(np.uint8))

if __name__ == "__main__":
    from PIL import ImageDraw
    order = [("cold", "TOO COLD"), ("comfort", "COMFORTABLE"), ("hot", "TOO HOT"), ("neutral", "NEUTRAL")]
    sheet = Image.new("RGB", (W * 4 + 50, H + 40), (60, 60, 60))
    d = ImageDraw.Draw(sheet)
    for i, (st, lb) in enumerate(order):
        im = render(st); im.save(f"v3/base_{st}.png")
        sheet.paste(im, (10 + i * (W + 10), 30)); d.text((14 + i * (W + 10), 10), lb, fill="white")
    sheet.save("v3/states_v3.png")
