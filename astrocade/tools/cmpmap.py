#!/usr/bin/env python3
"""cmpmap.py -- check MAME snapshots against the generator's preview.

Every map scanline of each snapshot is compared with workfiles/preview.png
(the frame tools/mkmap.py expects), skipping the overlay colours (satellite,
trail, track). A band whose colour writes land a scanline early or late
shows up as a mismatched bottom or top scanline at that band's edge.

Usage: python3 tools/cmpmap.py SNAPSHOT.png [...]
Exit status 1 if any snapshot has a mismatched scanline.
"""

import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import mkmap  # noqa: E402

MAPTOP = 6          # iss.asm: the map's first screen row
XOFS, YOFS = 16, 22  # MAME astrocde: picture origin in the snapshot


def main():
    prev = Image.open(os.path.join(ROOT, "workfiles", "preview.png")) \
        .convert("RGB")
    ovl = {mkmap.astro_rgb(b) for b in mkmap.OVERLAY}
    failed = False
    for snap in sys.argv[1:]:
        im = Image.open(snap).convert("RGB")
        bad = []
        for r in range(mkmap.MH):
            for half in (0, 1):
                y = YOFS + 2 * (MAPTOP + r) + half
                n = 0
                for px in range(mkmap.MW):
                    got = im.getpixel((XOFS + 2 * px, y))
                    if got in ovl:
                        continue
                    if got != prev.getpixel((4 * px + 1, 4 * r + 1)):
                        n += 1
                if n:
                    bad.append((r, half, n))
        print(f"{snap}: {len(bad)} mismatched scanlines")
        for r, half, n in bad:
            print(f"  map row {r}, {'top' if half == 0 else 'bottom'} "
                  f"scanline: {n} px")
        failed |= bool(bad)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
