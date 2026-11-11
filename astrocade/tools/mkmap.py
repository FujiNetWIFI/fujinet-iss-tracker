#!/usr/bin/env python3
"""mkmap.py -- the Astrocade ISS tracker's world map and raster palettes.

The Astrocade shows 2 bits per pixel, but its 8 colour registers can be
rewritten from a line interrupt, and HORCB splits every line into a left
and a right palette. This script fits that machine to a real image.

  1. The source (NASA Blue Marble) is cut to the 160x80 map grid. Every
     map pixel is classed water or land by the rule the CoCo 3 map uses,
     with a class-pure average colour (coastal pixels don't go muddy).
  2. k-means splits the water into a few sea classes (deep, shallow) and
     the land into terrain classes (ice, desert, arid, grass, forest,
     tundra...). Each class gets ONE Astrocade colour, picked from its
     centre with the chroma boosted, because the Astrocade palette is far
     more saturated than the imagery and a plain nearest match is grey.
  3. Pixel value 3 is the overlay (satellite, trail, track), whose colour
     the program cycles; values 0-2 are map colours. Dynamic programming
     picks the band edges, each band's HORCB split column, and the three
     classes each half of the band shows, minimising the colour error of
     pixels whose class is not on hand. Since a class keeps its colour in
     every band, uniform regions never stripe and a band edge only shows
     where the classes really change.

Land and water stay distinct by construction: a water pixel may only take
a sea class, a land pixel only a land class, every half that holds both
keeps at least one of each, and no land colour is a blue.

Source : "Equirectangular projection SW.jpg" by Daniel R. Strebe (NASA
         Blue Marble imagery), CC BY-SA 3.0, the image the CoCo 3 and
         Intellivision maps also came from. Downloaded once into
         tools/cache/ (gitignored).
Output : map.inc (MAPRLE row-RLE bitmap, MAPSEA), bands.inc (MAPBND band
         table, included between the text-band entries in iss.asm) and
         workfiles/preview.png (the frame the generator expects MAME to
         show, 4x).

Requires Python 3, Pillow and numpy.
Usage   : python3 tools/mkmap.py [--bands N] [--land K] [--sea K]
"""

import argparse
import itertools
import math
import os
import subprocess
import sys

import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
CACHE = os.path.join(HERE, "cache", "bluemarble.jpg")
SRC_URL = ("https://upload.wikimedia.org/wikipedia/commons/8/83/"
           "Equirectangular_projection_SW.jpg")

MW, MH = 160, 80            # map pixels
BYTES = MW // 4             # bytes per row
SPLITS = BYTES + 1          # HORCB 0..40 (0 = whole line on the right palette)

HMIN = 2                    # band height bounds, rows: a band ISR needs
HMAX = 40                   # ~2.2 scanlines and a row is 2

OVERLAY = [0x52, 0x4C, 0x2B]  # the program's overlay colour cycle
OVL_SEP = 30.0              # min Delta E of any map colour from the overlay


# ---------------------------------------------------------------- colour

def astro_rgb(b):
    """RGB of colour byte b, exactly as MAME's astrocade_palette()."""
    hue, luma = b >> 3, (b & 7) * 2
    ang = hue / 32.0 * 2.0 * math.pi
    ry = np.float32(0.75 * math.sin(ang)) if hue else np.float32(0)
    by = np.float32(1.15 * math.cos(ang)) if hue else np.float32(0)
    y = np.float32(luma / 15.0)
    r = int((ry + y) * 255)
    g = int(((y - np.float32(0.299) * (ry + y) - np.float32(0.114) * (by + y))
             / np.float32(0.587)) * 255)
    bl = int((by + y) * 255)
    return tuple(max(0, min(255, v)) for v in (r, g, bl))


_M = np.array([[0.4124, 0.3576, 0.1805],
               [0.2126, 0.7152, 0.0722],
               [0.0193, 0.1192, 0.9505]])
_WHITE = np.array([0.95047, 1.0, 1.08883])


def srgb_to_lab(rgb):
    """rgb: array (..., 3) of 0-255 -> CIELAB (D65)."""
    c = np.asarray(rgb, dtype=np.float64) / 255.0
    c = np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
    xyz = c @ _M.T / _WHITE
    f = np.where(xyz > 216 / 24389, np.cbrt(xyz), (24389 / 27 * xyz + 16) / 116)
    lab = np.empty_like(f)
    lab[..., 0] = 116 * f[..., 1] - 16
    lab[..., 1] = 500 * (f[..., 0] - f[..., 1])
    lab[..., 2] = 200 * (f[..., 1] - f[..., 2])
    return lab


def lab_to_srgb(lab):
    """Inverse of srgb_to_lab, clipped to 0-255 uint8."""
    lab = np.asarray(lab, dtype=np.float64)
    fy = (lab[..., 0] + 16) / 116
    fx, fz = fy + lab[..., 1] / 500, fy - lab[..., 2] / 200
    inv = lambda t: np.where(t ** 3 > 216 / 24389, t ** 3,
                             (116 * t - 16) / (24389 / 27))
    xyz = np.stack([inv(fx), inv(fy), inv(fz)], axis=-1) * _WHITE
    c = np.clip(xyz @ np.linalg.inv(_M).T, 0, 1)
    c = np.where(c <= 0.0031308, 12.92 * c, 1.055 * c ** (1 / 2.4) - 0.055)
    return (np.clip(c, 0, 1) * 255 + 0.5).astype(np.uint8)


def build_palette():
    """Usable map colours: one byte per distinct RGB, clear of the overlay
    family (hues 1-10 are the violets, magentas and reds)."""
    ovl = srgb_to_lab([astro_rgb(b) for b in OVERLAY])
    seen, codes = set(), []
    for b in range(256):
        if 1 <= (b >> 3) <= 10:
            continue
        rgb = astro_rgb(b)
        if rgb in seen:
            continue
        if np.min(np.linalg.norm(ovl - srgb_to_lab(rgb), axis=1)) < OVL_SEP:
            continue
        seen.add(rgb)
        codes.append(b)
    rgbs = np.array([astro_rgb(b) for b in codes], dtype=np.float64)
    return np.array(codes), srgb_to_lab(rgbs)


# ---------------------------------------------------------------- source

def load_source():
    if not os.path.exists(CACHE):
        os.makedirs(os.path.dirname(CACHE), exist_ok=True)
        subprocess.run(["curl", "-sL", "--max-time", "120", "-o", CACHE,
                        SRC_URL], check=True)
    im = Image.open(CACHE).convert("RGB")
    # A 7-px frame (white, grey, black) surrounds the map: crop it. The
    # 2-px graticule and the red equator inside go to a 5x5 median, which
    # doesn't move coastlines at this scale.
    w, h = im.size
    im = im.crop((7, 7, w - 7, h - 7))
    im = im.filter(ImageFilter.MedianFilter(5))
    im = im.resize((MW * 10, MH * 10), Image.LANCZOS)   # 10x10 per map pixel
    a = np.asarray(im, dtype=np.float64)
    r, b = a[..., 0], a[..., 2]
    water = (b > r + 30) & (b > 100)          # coco/support/genmap.py's rule
    cell = lambda x: x.reshape(MH, 10, MW, 10, *x.shape[2:]).sum(axis=(1, 3))
    wcount = cell(water.astype(np.float64))
    wsum = cell(a * water[..., None])
    lsum = cell(a * (~water)[..., None])
    is_water = wcount >= 50                    # area majority
    n = np.where(is_water, wcount, 100 - wcount)[..., None]
    rgb = np.where(is_water[..., None], wsum, lsum) / np.maximum(n, 1)
    return is_water, srgb_to_lab(rgb)


# ---------------------------------------------------------------- classes

def kmeans(x, k, iters=60):
    """Deterministic k-means (farthest-point init from the mean)."""
    cent = [x[np.argmin(np.linalg.norm(x - x.mean(0), axis=1))]]
    while len(cent) < k:
        d = np.min([np.linalg.norm(x - c, axis=1) for c in cent], axis=0)
        cent.append(x[np.argmax(d)])
    cent = np.array(cent)
    for _ in range(iters):
        lab = np.argmin(((x[:, None] - cent[None]) ** 2).sum(-1), axis=1)
        new = np.array([x[lab == i].mean(0) if np.any(lab == i) else cent[i]
                        for i in range(k)])
        if np.allclose(new, cent):
            break
        cent = new
    return cent, lab


def make_classes(water, lab, codes, pal_lab, nsea, nland, chroma, lweight,
                 sea_chroma):
    """Cluster sea and land; give each cluster one palette colour."""
    cls = np.zeros((MH, MW), dtype=int)
    table = []                    # (type, code, centre lab, count)
    used = set()
    for typ, mask, k in (("w", water, nsea), ("l", ~water, nland)):
        boost = sea_chroma if typ == "w" else chroma
        wv = np.array([1.0 if typ == "w" else lweight, 1.0, 1.0])
        x = lab[mask]
        cent, lbl = kmeans(x, k)
        order = np.argsort(-cent[:, 0])          # light to dark
        remap = np.empty(k, dtype=int)
        for new, old in enumerate(order):
            remap[old] = new
        base = len(table)
        for old in order:
            c = cent[old].copy()
            tgt = c.copy()
            tgt[1:] *= boost
            d = (((pal_lab - tgt) * wv) ** 2).sum(1)
            if typ == "l":
                # no blues on land: keep land colours out of hues 25-31
                for i, code in enumerate(codes):
                    if 25 <= (code >> 3) <= 31:
                        d[i] = math.inf
            for i in np.argsort(d):
                if int(codes[i]) not in used:
                    break
            used.add(int(codes[i]))
            table.append((typ, int(codes[i]), c, int(np.sum(lbl == old))))
        ids = base + remap[lbl]
        cls[mask] = ids
    return cls, table


# ---------------------------------------------------------------- fitting

class Fitter:
    def __init__(self, cls, table):
        self.cls = cls
        self.N = len(table)
        self.typ = [t[0] for t in table]
        col = srgb_to_lab([astro_rgb(t[1]) for t in table])
        d = col[:, None, :] - col[None, :, :]
        # conf[i, j]: squared error of showing class i in class j's colour;
        # crossing land/water is forbidden.
        self.conf = np.einsum("ijc,ijc->ij", d, d)
        for i in range(self.N):
            for j in range(self.N):
                if self.typ[i] != self.typ[j]:
                    self.conf[i, j] = math.inf
        # Colour 0 is the sea in every band, the text bands included (it
        # is the screen's background), so the ISR never rewrites it: every
        # subset holds the sea class 0 plus up to two land classes.
        assert self.typ[0] == "w" and self.typ.count("w") == 1
        self.subsets = [(0,) + c for size in (0, 1, 2)
                        for c in itertools.combinations(range(1, self.N), size)]
        # cost per (subset, class): min over the subset's colours
        self.sub_cost = np.array([[min(self.conf[i, j] for j in s)
                                   for i in range(self.N)]
                                  for s in self.subsets])

    def band(self, r0, r1):
        """Best (cost, split, left subset, right subset) for rows [r0,r1)."""
        onehot = np.zeros((MW, self.N))
        for y in range(r0, r1):
            np.add.at(onehot, (np.arange(MW), self.cls[y]), 1)
        pre = np.vstack([np.zeros(self.N), np.cumsum(onehot, axis=0)])
        best = (math.inf, None)
        for s in range(SPLITS):
            x = 4 * s
            tot, pick = 0.0, []
            for a, b in ((0, x), (x, MW)):
                cnt = pre[b] - pre[a]
                with np.errstate(invalid="ignore"):
                    c = np.where(cnt > 0, self.sub_cost * cnt, 0).sum(1)
                i = int(np.argmin(c))
                tot += c[i]
                pick.append(self.subsets[i])
            if tot < best[0]:
                best = (tot, (s, pick[0], pick[1]))
        return best


def fit(fitter, nbands):
    cost = {}
    for r0 in range(MH):
        for h in range(HMIN, HMAX + 1):
            if r0 + h > MH:
                break
            cost[(r0, r0 + h)] = fitter.band(r0, r0 + h)
    INF = math.inf
    dp = np.full((nbands + 1, MH + 1), INF)
    back = {}
    dp[0][0] = 0.0
    for n in range(1, nbands + 1):
        for r1 in range(1, MH + 1):
            for h in range(HMIN, HMAX + 1):
                r0 = r1 - h
                if r0 < 0:
                    break
                if dp[n - 1][r0] == INF:
                    continue
                c = dp[n - 1][r0] + cost[(r0, r1)][0]
                if c < dp[n][r1]:
                    dp[n][r1] = c
                    back[(n, r1)] = r0
    for n in range(1, nbands + 1):
        if dp[n][MH] < INF:
            print(f"  {n:2d} bands: substitution error "
                  f"{math.sqrt(dp[n][MH] / (MW * MH)):.2f}", file=sys.stderr)
    # fewest bands within 1% of the best: no line interrupt for nothing
    finite = dp[1:, MH]
    n = 1 + int(np.argmax(finite <= np.min(finite) * 1.01 + 1e-9))
    bands, r1 = [], MH
    while n:
        r0 = back[(n, r1)]
        bands.append((r0, r1) + cost[(r0, r1)][1])
        r1, n = r0, n - 1
    return bands[::-1]


def slot_order(bands, typ):
    """Give each half's classes to slots 0-2: the sea in slot 0, and each
    land class in the slot it had in the band above where possible (fewer
    registers change at an edge, so less shows if a write lands late)."""
    out = []
    prev = {"L": [0, None, None], "R": [0, None, None]}
    for r0, r1, s, left, right in bands:
        halves = {}
        for side, sub in (("L", left), ("R", right)):
            slots = [0, None, None]
            rest = [c for c in sub if c != 0]
            for i in (1, 2):
                c = prev[side][i]
                if c in rest:
                    slots[i] = c
                    rest.remove(c)
            for c in rest:
                slots[slots.index(None)] = c
            # unused slots repeat a used class: no new colour on screen
            for i in range(3):
                if slots[i] is None:
                    slots[i] = prev[side][i] if prev[side][i] is not None \
                        else sub[0]
            halves[side] = slots
            prev[side] = slots
        out.append((r0, r1, s, halves["L"], halves["R"], left, right))
    return out


def assign(bands, fitter):
    pix = np.zeros((MH, MW), dtype=np.uint8)
    for r0, r1, s, lslots, rslots, lsub, rsub in bands:
        for slots, sub, a, b in ((lslots, lsub, 0, 4 * s),
                                 (rslots, rsub, 4 * s, MW)):
            for y in range(r0, r1):
                for x in range(a, b):
                    i = fitter.cls[y, x]
                    j = min(sub, key=lambda j: fitter.conf[i, j])
                    pix[y, x] = slots.index(j)
    return pix


# ---------------------------------------------------------------- output

def rle_row(row):
    """Bytes of one row: 80H|n,b = n copies of b; n,b1..bn = literals."""
    out, lit, i = [], [], 0
    while i < len(row):
        j = i
        while j < len(row) and row[j] == row[i]:
            j += 1
        if j - i >= 3:
            if lit:
                out += [len(lit)] + lit
                lit = []
            out += [0x80 | (j - i), row[i]]
            i = j
        else:
            lit.append(row[i])
            i += 1
    if lit:
        out += [len(lit)] + lit
    return out


def pack(pix):
    rows = []
    for y in range(MH):
        r = []
        for x in range(0, MW, 4):
            p = pix[y, x:x + 4]
            r.append(int((p[0] << 6) | (p[1] << 4) | (p[2] << 2) | p[3]))
        rows.append(r)
    return rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bands", type=int, default=24,
                    help="max map bands (each costs one line interrupt)")
    ap.add_argument("--sea", type=int, default=1, help="sea classes")
    ap.add_argument("--land", type=int, default=7, help="land classes")
    ap.add_argument("--chroma", type=float, default=3.4,
                    help="boost class chroma before picking its colour")
    ap.add_argument("--sea-chroma", type=float, default=1.0,
                    help="boost of the sea classes' chroma")
    ap.add_argument("--lweight", type=float, default=0.6,
                    help="weight of lightness when picking class colours")
    ap.add_argument("--out", default=os.path.join(ROOT, "map.inc"))
    ap.add_argument("--preview",
                    default=os.path.join(ROOT, "workfiles", "preview.png"))
    args = ap.parse_args()

    codes, pal_lab = build_palette()
    water, lab = load_source()
    cls, table = make_classes(water, lab, codes, pal_lab, args.sea,
                              args.land, args.chroma, args.lweight,
                              args.sea_chroma)
    print("classes:", file=sys.stderr)
    for i, (typ, code, c, n) in enumerate(table):
        src = lab_to_srgb(c)
        print(f"  {i}: {'sea ' if typ == 'w' else 'land'} {n:5d} px  "
              f"source #{src[0]:02x}{src[1]:02x}{src[2]:02x} -> "
              f"{code:02X}H #%02x%02x%02x" % astro_rgb(code), file=sys.stderr)
    fitter = Fitter(cls, table)
    bands = slot_order(fit(fitter, args.bands), fitter.typ)
    pix = assign(bands, fitter)
    rle = [rle_row(r) for r in pack(pix)]
    nrle = sum(len(r) for r in rle)

    rows = []
    for r0, r1, s, lslots, rslots, _, _ in bands:
        left = [table[c][1] for c in lslots]
        right = [table[c][1] for c in rslots]
        if s == 0:
            left = right            # left palette unused: no change
        if s == BYTES:
            right = left
        rows.append((r0, r1, s, left, right))

    img = np.zeros((MH, MW, 3), dtype=np.uint8)
    for r0, r1, s, left, right in rows:
        for y in range(r0, r1):
            for x in range(MW):
                img[y, x] = astro_rgb((left if x < 4 * s else right)[pix[y, x]])
    os.makedirs(os.path.dirname(args.preview), exist_ok=True)
    Image.fromarray(img).resize((MW * 4, MH * 4), Image.NEAREST) \
        .save(args.preview)

    head = ("generated by tools/mkmap.py; do not edit.\n;\n"
            "; World map derived from \"Equirectangular projection SW.jpg\" by\n"
            "; Daniel R. Strebe (NASA Blue Marble imagery), CC BY-SA 3.0.\n;\n")
    with open(args.out, "w") as fp:
        w = fp.write
        w("; map.inc -- " + head)
        w(f"; {MW}x{MH} at 2bpp, {nrle} bytes of row RLE. Classes:\n")
        for i, (typ, code, c, n) in enumerate(table):
            w(f";   {code:02X}H {'sea ' if typ == 'w' else 'land'} "
              f"({n} px)\n")
        w(";\n; Colour 0 is the sea everywhere and colour 3 the overlay, so the\n")
        w("; line ISR loads only HORCB and colours 2 and 1 of each half.\n")
        w("MAPSEA  EQU     %03XH\n" % table[0][1])
        w("MAPNB   EQU     %d\n" % len(rows))
        w("\n; MAPRLE: per row, 80H|n,b = n copies of b; n,b... = n literals.\n")
        w("; Runs never cross a row; every row decodes to exactly 40 bytes.\n")
        w("MAPRLE:\n")
        for y, r in enumerate(rle):
            for i in range(0, len(r), 16):
                w("        DB      " + ",".join("%03XH" % v for v in r[i:i + 16])
                  + ("  ; row %d" % y if i == 0 else "") + "\n")
    bands_out = os.path.join(os.path.dirname(args.out), "bands.inc")
    with open(bands_out, "w") as fp:
        w = fp.write
        w("; bands.inc -- " + head)
        w("; One 6-byte entry per map band: HORCB, left colours 2,1, right\n")
        w("; colours 2,1, then the INLIN that fires the NEXT entry, BANDOFS\n")
        w("; scanlines before that band's first row. Map row r is screen row\n")
        w("; MAPTOP+r; the last band hands over to the text band at TXTLN.\n")
        w("MAPBND:\n")
        for i, (r0, r1, s, left, right) in enumerate(rows):
            nxt = ("TXTLN" if i == len(rows) - 1
                   else "2*(MAPTOP+%d)-BANDOFS" % rows[i + 1][0])
            w("        DB      %03XH,%03XH,%03XH,%03XH,%03XH,%s"
              "  ; rows %d-%d\n" % (s, left[2], left[1], right[2], right[1],
                                    nxt, r0, r1 - 1))
    edges = sum(1 for i in range(1, len(rows))
                for a, b in zip(rows[i - 1][3][1:] + rows[i - 1][4][1:]
                                + [rows[i - 1][2]],
                                rows[i][3][1:] + rows[i][4][1:] + [rows[i][2]])
                if a != b)
    print(f"wrote {args.out}: {len(rows)} bands, RLE {nrle} bytes, "
          f"table {6 * len(rows)} bytes, {edges} register changes at edges",
          file=sys.stderr)
    print(f"wrote {args.preview}", file=sys.stderr)


if __name__ == "__main__":
    main()
