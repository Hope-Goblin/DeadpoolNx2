#!/usr/bin/env python3
"""Draws the Switch button pictures (deadpool_button_pictures) and writes app/src/deadpool_button_pictures_data.h.

Every picture is drawn here, from shapes and the launcher's open font: nothing is taken from the game. button_pictures.json
holds only what is needed to recognise the game's own (their sizes and hashes) and to place the labels of its five
controller diagrams (positions, in pixels and in 4x4 blocks).

    python tools/button_pictures.py [--preview folder]      (needs numpy and Pillow 11.3 or later)
"""
import io, json, math, os, struct, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = os.path.join(HERE, "../switch2/launcher/fonts/Barlow-SemiBold.ttf")
FACTS = json.load(open(os.path.join(HERE, "button_pictures.json")))
S = 8  # drawn this many times larger, then reduced
WHITE, DARK, GREY, BLACK = (244, 246, 250, 255), (38, 41, 50, 235), (150, 160, 178, 255), (0, 0, 0, 255)
ORANGE = (228, 138, 38, 255)
SWAP = {"A": "B", "B": "A", "X": "Y", "Y": "X"}
# Two kinds of picture. Most name an input ("{ButtonA}"): by letter that is the Switch's A, by position its B. A few name an
# action by the button it had on the Xbox 360, and the port moves those four when it starts (host_path_file.cpp, the
# patched Coalesced.ini: jump A -> B, counter B -> A, light X -> Y, heavy Y -> X): the counter prompt, the marker and the
# diagrams' list. Those are swapped once more, and corrected for the "xbox" choice as well.
ACTIONS = ("CounterGraphic", "DP_KillCounterGraphic", "DP_CounterTarget", "DP_CounterTargetKill", "MarkerAssassinateXbox360")
XBOX = {"A": (126, 166, 52, 255), "B": (206, 36, 40, 255), "X": (74, 150, 200, 255), "Y": (232, 150, 38, 255)}


class Pen:
    def __init__(self, w, h):
        self.im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)

    def v(self, p): return [c * S for c in p]
    def disc(self, x, y, r, fill=None, ring=None, width=0):
        if ring: self.d.ellipse(self.v((x - r, y - r, x + r, y + r)), fill=ring); r -= width
        if fill or ring: self.d.ellipse(self.v((x - r, y - r, x + r, y + r)), fill=fill or (0, 0, 0, 0))
    def oval(self, x, y, rx, ry, fill, ring, width):
        self.d.ellipse(self.v((x - rx, y - ry, x + rx, y + ry)), fill=ring)
        self.d.ellipse(self.v((x - rx + width, y - ry + width, x + rx - width, y + ry - width)), fill=fill)
    def bar(self, x0, y0, x1, y1, fill, r=0): self.d.rounded_rectangle(self.v((x0, y0, x1, y1)), r * S, fill=fill)
    def poly(self, pts, fill): self.d.polygon([(x * S, y * S) for x, y in pts], fill=fill)
    def line(self, pts, fill, width):
        self.d.line([(x * S, y * S) for x, y in pts], fill=fill, width=int(width * S), joint="curve")
        for x, y in (pts[0], pts[-1]): self.disc(x, y, width / 2, fill)
    def text(self, x, y, s, size, fill, bold=0.0, slant=0.0, anchor="mm"):
        """Centred on its ink, not on the font's line."""
        f = ImageFont.truetype(FONT, int(size * S))
        b = f.getbbox(s, stroke_width=int(bold * S))
        m = Image.new("L", (b[2] - b[0] + 4 * S, b[3] - b[1] + 4 * S))
        ImageDraw.Draw(m).text((2 * S - b[0], 2 * S - b[1]), s, 255, f, stroke_width=int(bold * S))
        if slant:
            m = m.transform((m.width + int(slant * m.height), m.height), Image.AFFINE, (1, slant, -slant * m.height, 0, 1, 0), Image.BILINEAR)
        i = m.getbbox(); m = m.crop(i)
        px = x * S - m.width / 2 if anchor[0] == "m" else x * S - m.width
        self.im.paste(Image.new("RGBA", m.size, fill), (int(px), int(y * S - m.height / 2)), m)
    def shadow(self, blur, alpha, dx=0.0, dy=0.0):
        a = self.im.getchannel("A").filter(ImageFilter.GaussianBlur(blur * S)).point(lambda v: min(255, int(v * alpha)))
        under = Image.new("RGBA", self.im.size, (0, 0, 0, 0)); under.paste(Image.new("RGBA", self.im.size, BLACK), (int(dx * S), int(dy * S)), a)
        self.im = Image.alpha_composite(under, self.im); self.d = ImageDraw.Draw(self.im)
    def done(self):
        """Reduced with the colours weighted by their alpha; clear pixels take the picture's mean colour (no dark rims)."""
        a = np.asarray(self.im, np.float64); w, h = self.im.width // S, self.im.height // S
        c = a[..., :3] * a[..., 3:]
        c = c.reshape(h, S, w, S, 3).sum((1, 3)); al = a[..., 3].reshape(h, S, w, S).sum((1, 3))
        out = np.zeros((h, w, 4)); hit = al > 0
        out[hit, :3] = c[hit] / al[hit][:, None]; out[..., 3] = al / (S * S)
        if hit.any(): out[~hit, :3] = c.sum((0, 1)) / al.sum()
        return Image.fromarray(np.clip(out + 0.5, 0, 255).astype(np.uint8), "RGBA")


def face(n, letter):
    k = n / 32; p = Pen(n, n); w = 2.2 * k if n == 32 else 3.4
    p.disc(16 * k, 16 * k, 13 * k if n == 32 else 28, DARK, WHITE, w)
    p.text(16 * k, 16 * k, letter, 19 * k if n == 32 else 42, WHITE, 0.45 * k)
    return p
def front(letter, off):  # the store's and the lists': a filled button, or its outline when it cannot be used
    p = Pen(32, 32)
    if off: p.disc(16, 16, 13, (120, 128, 146, 150), WHITE, 2.4); p.text(16, 16, letter, 18, WHITE, 0.45)
    else: p.disc(16, 16, 13, WHITE, BLACK, 2.4); p.text(16, 16, letter, 18, (24, 26, 32, 255), 0.45)
    return p
def sign(n, plus):
    k = n / 32; p = Pen(n, n); r = 10 if n == 32 else 19; c = n / 2
    p.disc(c, c, r, DARK, WHITE, 2 if n == 32 else 3.2)
    l, t = r * 0.52, r * 0.13
    p.bar(c - l, c - t, c + l, c + t, WHITE)
    if plus: p.bar(c - t, c - l, c + t, c + l, WHITE)
    return p
def shoulder(n, text, right):
    """L and R: a low, wide button, its outer top corner round. ZL and ZR: a taller one."""
    k = n / 32; p = Pen(n, n); z = len(text) == 2
    x0, x1, y0, y1 = (3, 29, 5, 28) if z else (2, 30, 8, 25)
    def shape(i, fill):
        a, b, c, d = x0 * k + i, x1 * k - i, y0 * k + i, y1 * k - i; big = min(d - c, (11 if z else 12) * k); small = 4 * k - i / 2
        pts = []
        for (cx, cy, r, t) in ((a + big, c + big, big, 180), (b - small, c + small, small, 270), (b - small, d - small, small, 0), (a + small, d - small, small, 90)):
            pts += [(cx + r * math.cos(math.radians(t + q)), cy + r * math.sin(math.radians(t + q))) for q in range(0, 91, 6)]
        p.poly([((n - x) if right else x, y) for x, y in pts], fill)
    shape(0, WHITE); shape(1.9 * k if n == 32 else 3.2, DARK)
    p.text(16 * k, (16.5 if z else 16.7) * k, text, (15 if z else 14) * k, WHITE, 0.35 * k)
    return p
def stick(n, letter, pressed, main=WHITE, inner=DARK):
    k = n / 32; p = Pen(n, n); y = 17.5 if pressed else 16; r = 11.2 if pressed else 13
    p.disc(16 * k, y * k, r * k, inner, main, 1.6 * k)
    p.disc(16 * k, y * k, (r - 3) * k, None, main, 0.8 * k); p.disc(16 * k, y * k, (r - 3.8) * k, inner)
    p.text(16 * k, y * k, letter, 13 * k, main, 0.4 * k)
    if pressed:
        for s, c in ((1.3, DARK), (0, main)): p.poly([((9.5 - s) * k, (1 - s) * k), ((22.5 + s) * k, (1 - s) * k), (16 * k, (8 + s) * k)], c)
    return p
def dpad(way):
    p = Pen(64, 64); q = {"UP": 0, "RIGHT": 1, "DOWN": 2, "LEFT": 3}[way]
    cx, cy = [(32, 37), (27, 32), (32, 27), (37, 32)][q]; r, t = 21, 7.5
    for i, c in ((0, WHITE), (2.6, DARK)):
        p.bar(cx - t - 2.6 + i, cy - r + i, cx + t + 2.6 - i, cy + r - i, c, 3); p.bar(cx - r + i, cy - t - 2.6 + i, cx + r - i, cy + t + 2.6 - i, c, 3)
    p.bar(cx - t, cy - t, cx + t, cy + t, DARK)
    def turn(pts): return [(cx + x * [1, 0, -1, 0][q] - y * [0, 1, 0, -1][q], cy + x * [0, 1, 0, -1][q] + y * [1, 0, -1, 0][q]) for x, y in pts]
    p.poly(turn([(-t - 0.4, -r + 2), (t + 0.4, -r + 2), (t + 0.4, -t), (0, -1), (-t - 0.4, -t)]), WHITE)
    p.poly(turn([(-7, -r - 3.5), (7, -r - 3.5), (0, -r - 12)]), WHITE)
    return p
def counter(n, letter, kill):  # the counter prompt: a disc on a dotted halo
    p = Pen(n, n); k = n / 64; cx, cy, r, step = (32 * k, 32 * k, 17 * k, 3.7 * k)
    for i in range(-14, 15):
        for j in range(-14, 15):
            x, y = cx + (i + (j & 1) / 2) * step * 1.1, cy + j * step * 0.95; e = math.hypot(x - cx, y - cy)
            s = 1.75 * k * (1 - (e - r) / (30.5 * k - r)) if e > r else 0
            if s > 0.12 * k and e + s < 31.5 * k: p.disc(x, y, s, BLACK)
    p.disc(cx, cy, r + 0.5 * k, BLACK); p.disc(cx, cy, r - 3.2 * k, (222, 20, 24, 255) if kill else (255, 255, 255, 255))
    p.text(cx, cy, letter, 20 * k, (255, 255, 255, 255) if kill else BLACK, 0.55 * k, 0.22)
    return p
def marker(letter):  # above an enemy who can be taken down silently
    p = Pen(64, 64); c = (40, 214, 232, 255)
    p.poly([(24, 43), (40, 43), (32, 55)], c); p.disc(32, 27, 17, (12, 40, 54, 235), c, 3.2); p.text(32, 27, letter, 25, (190, 250, 255, 255), 0.5)
    p.shadow(1.6, 0.9); return p


def curve(pts, steps=14):  # Catmull-Rom through the points
    q = [pts[0]] + pts + [pts[-1]]; out = []
    for a, b, c, d in zip(q, q[1:], q[2:], q[3:]):
        for i in range(steps):
            t = i / steps
            out.append(tuple(0.5 * (2 * b[j] + (c[j] - a[j]) * t + (2 * a[j] - 5 * b[j] + 4 * c[j] - d[j]) * t * t + (3 * b[j] - a[j] - 3 * c[j] + d[j]) * t ** 3) for j in (0, 1)))
    return out + [pts[-1]]
def controller(p):  # an outline of a two-handed Switch controller where the diagram has the Xbox 360's
    soft = (170, 104, 34, 255)
    half = [(494, 106), (560, 105), (618, 103), (646, 116), (662, 150), (676, 210), (685, 270), (683, 312), (666, 331), (644, 326), (622, 298), (596, 270), (560, 260), (494, 259)]
    for side in (1, -1):
        m = lambda pts: [(494 + (x - 494) * side, y) for x, y in pts]
        p.line(m(curve(half)), ORANGE, 2)
        p.line(m(curve([(560, 100), (575, 92), (610, 91), (640, 98), (656, 116)])), ORANGE, 2)  # L, R
        p.line(m(curve([(664, 158), (650, 190), (640, 240), (646, 290), (668, 330)])), soft, 1.2)  # the grip
    for x, y in ((384, 153), (550, 214)):
        p.disc(x, y, 30, (0, 0, 0, 0), soft, 1.2); p.disc(x, y, 23, (0, 0, 0, 0), ORANGE, 2.4); p.disc(x, y, 16, (0, 0, 0, 0), ORANGE, 1.4)
    x, y, r, t = 436, 214, 25, 8  # the direction buttons
    p.line([(x - t, y - r), (x + t, y - r), (x + t, y - t), (x + r, y - t), (x + r, y + t), (x + t, y + t), (x + t, y + r), (x - t, y + r), (x - t, y + t), (x - r, y + t), (x - r, y - t), (x - t, y - t), (x - t, y - r)], ORANGE, 2.2)
    for x, l in ((452, 0), (536, 1)):
        p.bar(x - 6, 134, x + 6, 136.6, ORANGE)
        if l: p.bar(x - 1.3, 129.3, x + 1.3, 141.3, ORANGE)
    p.bar(462, 156, 474, 168, ORANGE, 2); p.bar(464, 158, 472, 166, (0, 0, 0, 0), 1); p.disc(468, 162, 2.2, ORANGE)
    p.disc(520, 162, 7.5, (0, 0, 0, 0), ORANGE, 1.8); p.poly([(516, 162), (520, 158), (524, 162), (524, 165.5), (516, 165.5)], ORANGE)
    for x, y, l in ((608, 125, "X"), (637, 153, "A"), (608, 181, "B"), (579, 153, "Y")):
        p.disc(x, y, 13, (0, 0, 0, 0), ORANGE, 2.2); p.text(x, y, l, 17, ORANGE, 0.5)
def blocks_of(runs):
    m = np.zeros(128 * 256, bool)
    for i, n in runs: m[i:i + n] = True
    return m
def diagram(labels, way):
    """-> the picture and which of its blocks replace the game's. 'way': by letter, by position, the game's own look."""
    p = Pen(1024, 512)
    if way < 2: controller(p)
    for y, l in ((125, "X"), (158, "Y"), (190, "A"), (223, "B")):  # light, heavy, jump, counter
        l = l if way == 1 else SWAP[l]; c = XBOX[l] if way == 2 else WHITE
        p.disc(717.7, y, 12, (18, 19, 24, 255), c, 1.9); p.text(717.7, y, l, 16, c, 0.4)
    if way == 2:
        p.shadow(1.3, 0.75, 0.6, 1.0); return p.done(), blocks_of(FACTS["icons"])
    p.disc(413.5, 330, 12, DARK, ORANGE, 2.4); p.bar(407.5, 328.6, 419.5, 331.4, ORANGE)  # minus, where Back was
    take = blocks_of(FACTS["controller"]) | blocks_of(FACTS["icons"])
    for old, new in (("LT", "ZL"), ("RT", "ZR"), ("LB", "L"), ("RB", "R")):
        x0, y0, x1, y1 = labels[old]
        if old in ("LB", "RB") or x1 - x0 > 20: new += ":"  # the box takes in the game's colon there
        p.text(x1 - 0.5, (y0 + y1) / 2 - 0.3, new, 15.5, ORANGE, 0.55, 0.12, "rm")
        b = np.zeros((128, 256), bool); b[(y0 - 1) // 4:(y1 + 5) // 4, (x0 - 1) // 4:(x1 + 3) // 4] = True; take |= b.ravel()
    x0, y0, x1, y1 = labels["RS"]; cx = (x0 + x1) / 2
    p.disc(cx, y0 + 22, 15, DARK, ORANGE, 2.2); p.disc(cx, y0 + 22, 11, DARK, ORANGE, 1); p.text(cx, y0 + 22, "R", 14, ORANGE, 0.4)
    for s, c in ((1.8, (0, 0, 0, 0)), (0, ORANGE)): p.poly([(cx - 9 - s, y0 - s), (cx + 9 + s, y0 - s), (cx, y0 + 9 + s)], c)
    b = np.zeros((128, 256), bool); b[(y0 - 2) // 4:(y1 + 5) // 4, (x0 - 1) // 4:(x1 + 3) // 4] = True; take |= b.ravel()
    p.shadow(1.3, 0.75, 0.6, 1.0)
    im = p.done(); a = np.asarray(im)[..., 3].reshape(128, 4, 256, 4).max((1, 3)).ravel()
    ours = (a > 24) & ~blocks_of(FACTS["text"])
    lost = (a > 120) & blocks_of(FACTS["text"]) & ~take
    if lost.any(): print("  drawn over text:", [(int(i % 256 * 4), int(i // 256 * 4)) for i in np.flatnonzero(lost)][:8])
    return im, take | ours


def picture(name, swapped):
    if name in ACTIONS: swapped = not swapped
    sw = (lambda l: SWAP[l]) if swapped else (lambda l: l); n = FACTS["pictures"][name]["size"]
    if name in ("CounterGraphic", "DP_KillCounterGraphic", "DP_CounterTarget", "DP_CounterTargetKill"): return counter(n, sw("B"), "Kill" in name)
    if name == "MarkerAssassinateXbox360": return marker(sw("X"))
    if name.startswith("DP_Gamepad_"): return front(sw(name[11]), name.endswith("Disabled"))
    if name.startswith("GamepadFaceButton"): return face(n, sw(name[17]))
    if name.startswith("GamepadDpad"): return dpad(name[11:].upper())
    if name.endswith("Stick"): return stick(n, name[7], False)
    key = name.replace("GamepadButton", "").replace("Gamepad_", "").replace("_64", "").upper()
    if key in SWAP: return face(n, sw(key))
    if key in ("BACK", "START"): return sign(n, key == "START")
    if key[0] == "D": return dpad(key[1:])
    if key in ("L3", "R3", "LS", "RS"): return stick(n, key[0], key[1] == "3")
    return shoulder(n, {"L1": "L", "LB": "L", "R1": "R", "RB": "R", "L2": "ZL", "LT": "ZL", "R2": "ZR", "RT": "ZR"}[key], key[0] == "R")


def dxt5(im):
    f = io.BytesIO(); im.save(f, "DDS", pixel_format="DXT5"); return f.getvalue()[128:]


def main():
    preview = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else None
    lists, index, data, known, entries, unique = [], [], bytearray(), {}, [], {}
    def add(bl, ids):
        key = bytes(bl), tuple(ids)
        if key not in known:
            known[key] = len(lists); lists.append((len(index), len(ids)))
            for k, i in enumerate(ids):
                b = bytes(bl[k * 16:k * 16 + 16])
                if b not in unique: unique[b] = len(unique); data.extend(b)
                index.append((i, unique[b]))
        return known[key]
    shown = {0: [], 1: []}
    for name, f in FACTS["pictures"].items():
        e = []
        for swapped in (0, 1):
            im = picture(name, swapped).done(); shown[swapped].append((name, im)); e.append(add(dxt5(im), range((f["size"] // 4) ** 2)))
        e.append(e[0] if name in ACTIONS else 65535)
        entries.append((f["hash"], f["size"], f["size"], e, name))
    dia = {}
    for lang, f in FACTS["diagrams"].items():
        e = []
        for swapped in (0, 1, 2):
            print(lang, swapped); im, take = diagram(f["labels"], swapped); b = dxt5(im); ids = [int(i) for i in np.flatnonzero(take)]
            dia[lang, swapped] = im, take
            e.append(add(b"".join(b[i * 16:i * 16 + 16] for i in ids), ids))
        entries.append((f["hash"], 1024, 512, e, "controller diagram, " + lang))
    out = os.path.join(HERE, "../app/src/deadpool_button_pictures_data.h")
    with open(out, "w", newline="\n") as h:
        h.write("// Written by tools/button_pictures.py: our own drawings, as DXT5 blocks. Do not edit.\n#pragma once\n#include <cstdint>\n\nnamespace deadpool::pictures {\n\n")
        h.write("// Entries [first, first + count) of kPlaces: the place in the picture (row by row, 4x4 texels each) and which of kBlocks.\nstruct List { uint32_t first, count; };\n")
        h.write("// 'hash': of the game's picture. 'list': ours by letter, by position (input_xbox_layout), and for the game's own look\n// (65535: its picture stays).\nstruct Picture { uint64_t hash; uint16_t width, height; uint16_t list[3]; };\n\n")
        h.write("inline constexpr Picture kPictures[] = {\n" + "".join("    {0x%sull, %d, %d, {%d, %d, %d}},  // %s\n" % (a, w, hh, *e, n) for a, w, hh, e, n in entries) + "};\n")
        h.write("inline constexpr List kLists[] = {\n" + "".join("    {%d, %d},\n" % l for l in lists) + "};\n")
        def rows(v, fmt, n): return "".join("    " + " ".join(fmt % x for x in v[i:i + n]) + "\n" for i in range(0, len(v), n))
        h.write("inline constexpr uint16_t kPlaces[][2] = {\n" + rows(index, "{%d,%d},", 16) + "};\n")
        h.write("inline constexpr uint64_t kBlocks[][2] = {\n" + rows(list(struct.iter_unpack("<2Q", bytes(data))), "{0x%xull, 0x%xull},", 3) + "};\n\n}  // namespace deadpool::pictures\n")
    assert len(unique) < 65536
    print(len(entries), "pictures,", len(lists), "lists,", len(data), "bytes of blocks")
    if preview:
        for swapped in (0, 1):
            sh = Image.new("RGB", (10 * 134, 6 * 134), (70, 90, 120))
            for i, (n, im) in enumerate(shown[swapped]):
                im = im.resize((128, 128), Image.LANCZOS); sh.paste(im, (i % 10 * 134 + 3, i // 10 * 134 + 3), im)
            sh.save(os.path.join(preview, "new%d.png" % swapped))
        import pickle; pickle.dump(dia, open(os.path.join(preview, "dia.pkl"), "wb"))


if __name__ == "__main__":
    main()
