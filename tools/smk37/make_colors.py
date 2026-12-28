#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Coral37 contributors
"""Coral37's colours: firmware/src/cf_smkcol.h, the one table that the screen and the pads' lights take theirs from.

  python3 tools/smk37/make_colors.py            writes the header
  python3 tools/smk37/make_colors.py check      only checks that the header is what this makes

Change a colour: change it in BASE and run this. A set is BASE seen in another light (SETS); to give a set a colour of
its own, name it in its "own". The lights follow: an LED mixes light and has no dark, so it takes the hue at full light,
the greens and blues a little back (they are the stronger ones), and the chord pads some white, as on the screen. Yellow
is the difficult one: it takes more green, and neither white nor blue.
"""
import math
import sys

OUT = "firmware/src/cf_smkcol.h"
# the drums: a drum has its colour on its pad, in the sequencer and on the rhythm page
# the chords: a kind of chord has its colour on its pad, behind its name and in the sequencer (cf_smkn.c SMF_*, from 1)
BASE = {
    "kick": (240, 84, 70), "snare": (246, 200, 70), "clap": (244, 104, 156), "hat": (72, 206, 212),
    "open": (92, 150, 246), "tom": (98, 202, 106), "rim": (172, 132, 244), "bell": (230, 200, 164),
    "major": (240, 184, 76), "minor": (50, 80, 116), "sus": (178, 214, 200), "dim": (96, 62, 92), "seventh": (228, 134, 84),
    "major 7": (240, 196, 168), "minor 7": (70, 106, 126), "sixth": (200, 206, 96), "minor major 7": (54, 90, 84),
    "ninth": (243, 216, 140),
}
DRUMS = ["kick", "snare", "clap", "hat", "open", "tom", "rim", "bell"]
KINDS = [k for k in BASE if k not in DRUMS]
# c: how colourful, l: how light, tint: a shift of the white (OKLab a, b), as a warmer or a cooler light does
SETS = [
    ("Coral", {}),
    ("Candy", {"c": 1.22, "l": 1.0}),
    ("Pastel", {"c": 0.62, "l": 1.05, "own": {"minor 7": (82, 103, 116), "minor major 7": (66, 92, 84)}}),
    ("Sunset", {"c": 1.02, "l": 0.99, "tint": (0.018, 0.034)}),
    ("Ocean", {"c": 0.92, "l": 0.99, "tint": (-0.030, -0.020)}),
]


def lin(v):
    v /= 255
    return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4


def unlin(v):
    v = min(1, max(0, v))
    return round(255 * (12.92 * v if v <= 0.0031308 else 1.055 * v ** (1 / 2.4) - 0.055))


def lab(rgb):
    r, g, b = map(lin, rgb)
    l, m, s = (0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b, 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b,
               0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b)
    l, m, s = (x ** (1 / 3) for x in (l, m, s))
    return (0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s, 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s)


def raw(L, a, b):
    l, m, s = ((L + 0.3963377774 * a + 0.2158037573 * b) ** 3, (L - 0.1055613458 * a - 0.0638541728 * b) ** 3,
               (L - 0.0894841775 * a - 1.2914855480 * b) ** 3)
    return (4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s, -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
            -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s)


def rgb(L, a, b):
    while any(v < -0.0005 or v > 1.0005 for v in raw(L, a, b)):    # (out of the screen's range: less colour, same hue)
        a, b = a * 0.97, b * 0.97
    return tuple(unlin(v) for v in raw(L, a, b))


def seen(c, s):
    L, a, b = lab(c)
    k, (x, y) = s.get("c", 1), s.get("tint", (0, 0))
    return rgb(min(0.97, L * s.get("l", 1)), a * k + x, b * k + y) if s else c


def led(c, white):                                # 0..63 each
    top = max(c)
    y = min(1, max(0, 2 * (min(c[0], c[1]) - c[2]) / top))   # how yellow: there is no yellow lamp, only red and green
    white *= 1 - y                                # (a little blue in it makes it peach, too little green orange)
    v = [(x / top) ** 2.0 for x in c]
    v = [x * (1 - white) + white for x in v]
    v = [v[0], v[1] * (0.72 + 0.18 * y), v[2] * 0.88 * (1 - 0.85 * y)]
    k = min(63 / max(v), 104 / sum(v))            # (a mixed one is three lamps: not brighter than a plain one)
    return tuple(round(x * k) for x in v)


def lum(c):
    r, g, b = map(lin, c)
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def contrast(a, b):
    a, b = sorted((lum(a), lum(b)))
    return (b + 0.05) / (a + 0.05)


def table():
    out = []
    for name, s in SETS:
        own = s.get("own", {})
        out.append((name, {k: own.get(k) or seen(v, {x: y for x, y in s.items() if x != "own"}) for k, v in BASE.items()}))
    return out


def dist(a, b):
    return math.dist(lab(a), lab(b))


def check(t):
    bad = 0
    for name, c in t:
        for d in DRUMS + ["major"]:               # (letters in it on black, and black letters on it)
            if contrast(c[d], (0, 0, 0)) < 5.5:
                print(f"{name}: {d} is too dark, {contrast(c[d], (0, 0, 0)):.1f}")
                bad = 1
        for k in KINDS:                           # (a chord's name on it: cf_smkv.c smk_field's ink)
            m = max(contrast(c[k], (37, 29, 24)), contrast(c[k], (253, 246, 234)))
            if m < 5:
                print(f"{name}: the name on {k} is hard to read, {m:.1f}")
                bad = 1
        for g in (DRUMS, KINDS):
            for i, a in enumerate(g):
                for b in g[i + 1:]:
                    if dist(c[a], c[b]) < 0.04:
                        print(f"{name}: {a} and {b} look alike, {dist(c[a], c[b]):.3f}")
                        bad = 1
    return bad


def header(t):
    def rows(names, f):
        return ", ".join("{%d, %d, %d}" % f(c) for c in names)

    def wrap(s):
        r, line = [], "      "
        for w in s.replace("}, ", "},|").split("|"):
            if len(line) + len(w) > 118:
                r.append(line.rstrip())
                line = "      "
            line += w + " "
        return "\n".join(r + [line.rstrip()])
    o = ["/* SPDX-License-Identifier: GPL-3.0-only", " * Copyright (C) 2026 Coral37 contributors */",
         "/* The colours, made by tools/smk37/make_colors.py: change them there. One table for the screen and for the pads'",
         " * lights; GLOBE > Pads > COLORS picks the set. kind: " + ", ".join(KINDS) + ";",
         " * drum: " + ", ".join(DRUMS) + ". The lights: 0..63 */",
         f"#define SMK_NCOL {len(t)}u",
         "typedef struct { uint8_t kind[10][3], drum[8][3], kind_led[10][3], drum_led[8][3]; } smk_col_t;",
         "static const char *const SMK_COL_NAME[SMK_NCOL] = {" + ", ".join(f'"{n}"' for n, _ in t) + "};",
         "static const smk_col_t SMK_COL[SMK_NCOL] = {"]
    for n, c in t:
        o.append(f"    {{  /* {n} */")
        o.append(wrap("{" + rows([c[k] for k in KINDS], lambda x: x) + "},"))
        o.append(wrap("{" + rows([c[k] for k in DRUMS], lambda x: x) + "},"))
        o.append(wrap("{" + rows([c[k] for k in KINDS], lambda x: led(x, 0.16)) + "},"))
        o.append(wrap("{" + rows([c[k] for k in DRUMS], lambda x: led(x, 0.03)) + "}"))
        o.append("    },")
    return "\n".join(o + ["};", ""])


if __name__ == "__main__":
    T = table()
    bad = check(T)
    H = header(T)
    if "check" in sys.argv:
        bad |= open(OUT).read() != H
        print("colours:", "FAIL" if bad else "ok: readable, told apart, the header is this table's")
        sys.exit(bad)
    open(OUT, "w", newline="\n").write(H)
    sys.exit(bad)
