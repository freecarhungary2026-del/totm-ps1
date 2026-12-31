#!/usr/bin/env python3
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src" / "art.c"
OUT_H = ROOT / "src" / "psx_art.h"
OUT_C = ROOT / "src" / "psx_art.c"

PAGE_W = 255
PAGE_H = 255
PAGES = 6

text = SRC.read_text()
sprites = [tuple(map(int, m)) for m in re.findall(r"\{(\d+),(\d+),(\d+)\}", re.search(r"tm_sprites\[821\] = \{(.*?)\};", text, re.S).group(1))]
glyphs = [tuple(map(int, m)) for m in re.findall(r"\{(\d+),(\d+),(\d+),(\d+),(-?\d+),(-?\d+)\}", re.search(r"tm_glyphs\[96\] = \{(.*?)\};", text, re.S).group(1))]

items = []
item_index = {}


def add_item(key, w, h):
    if w <= 0 or h <= 0:
        return None
    if key not in item_index:
        item_index[key] = len(items)
        items.append((w, h))
    return item_index[key]


sprite_items = []
for i, (w, h, at) in enumerate(sprites):
    sprite_items.append(add_item(("s", w, h, at), w, h))

glyph_items = []
for i, (at, w, h, adv, x, y) in enumerate(glyphs):
    glyph_items.append(add_item(("g", at, w, h), w, h))

order = sorted(range(len(items)), key=lambda i: (-items[i][1], -items[i][0]))
shelves = [[] for _ in range(PAGES)]
places = {}

for idx in order:
    w, h = items[idx]
    placed = False
    for p in range(PAGES):
        for sh in shelves[p]:
            y, shh, used = sh
            if shh == h and used + w <= PAGE_W:
                places[idx] = (p, used, y)
                sh[2] += w
                placed = True
                break
        if placed:
            break
    if not placed:
        for p in range(PAGES):
            y = sum(sh[1] for sh in shelves[p])
            if y + h <= PAGE_H:
                shelves[p].append([y, h, w])
                places[idx] = (p, 0, y)
                placed = True
                break
    if not placed:
        raise SystemExit(f"failed to pack item {idx}: {w}x{h}")

print("packed", len(items), "unique items into", PAGES, "pages, used heights:", [sum(sh[1] for sh in ps) for ps in shelves])

sprite_meta = [(0, 0, 0)] * len(sprites)
for i, idx in enumerate(sprite_items):
    if idx is not None:
        sprite_meta[i] = places[idx]

glyph_meta = [(0, 0, 0)] * len(glyphs)
for i, idx in enumerate(glyph_items):
    if idx is not None:
        glyph_meta[i] = places[idx]

h = []
h.append("#ifndef PSX_ART_H")
h.append("#define PSX_ART_H")
h.append("#include <stdint.h>")
h.append("")
h.append("typedef struct { uint8_t page, u, v; } psx_art_pos;")
h.append("#define PSX_ART_PAGES %d" % PAGES)
h.append("#define PSX_ART_SPRITES %d" % len(sprites))
h.append("#define PSX_ART_GLYPHS %d" % len(glyphs))
h.append("extern const psx_art_pos psx_art_sprite[PSX_ART_SPRITES];")
h.append("extern const psx_art_pos psx_art_glyph[PSX_ART_GLYPHS];")
h.append("#endif")
OUT_H.write_text("\n".join(h) + "\n")

c = []
c.append('#include "psx_art.h"')
c.append("")
c.append("const psx_art_pos psx_art_sprite[PSX_ART_SPRITES] = {")
for i in range(0, len(sprite_meta), 8):
    chunk = sprite_meta[i:i + 8]
    c.append("  " + ", ".join("{%d,%d,%d}" % p for p in chunk) + ",")
c.append("};")
c.append("")
c.append("const psx_art_pos psx_art_glyph[PSX_ART_GLYPHS] = {")
for i in range(0, len(glyph_meta), 8):
    chunk = glyph_meta[i:i + 8]
    c.append("  " + ", ".join("{%d,%d,%d}" % p for p in chunk) + ",")
c.append("};")
OUT_C.write_text("\n".join(c) + "\n")
