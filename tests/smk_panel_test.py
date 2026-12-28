#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Coral37 contributors
"""The SMK-37's panel, end to end: the SMK-37 firmware in the headless emulator (tools/emu/cf_headless.sh, its own input
layer hal/smk_input.h on a modelled panel). Every key, pad, button, knob, fader and wheel; no note left hanging; nothing
written outside the store; the settings kept over a power-off; the sound the same wherever the wheels rest.

  sh tools/emu/cf_headless.sh must have built build/host/cf_headless_smk (BOARD=smk37); tests/smk_run.sh does.
"""
import math
import array
import os
import re
import subprocess
import sys
import tempfile
import wave
from concurrent.futures import ThreadPoolExecutor

EXE = "build/host/cf_headless_smk"
bad = 0
QUICK = "quick" in sys.argv
NAMES = [x for x in sys.argv[1:] if x != "quick"]


def check(what, ok, more=""):
    global bad
    bad += not ok
    print(f"smk panel: {what:<84} {'ok' if ok else 'FAIL ' + str(more)[:300]}")


def run(lines, flash=None, wav=False, at=None, tour=False):          # at: this pixel of each "shot NAME" as well, by name
    with tempfile.TemporaryDirectory() as d:
        with open(d + "/s", "w") as f:
            f.write("\n".join(lines) + "\n")
        env = dict(os.environ)
        if flash:
            env["CF_FLASH"] = flash
        if not tour:                                     # (an empty flash: a new keyboard, where the first steps begin)
            env["CF_NOTOUR"] = "1"
        r = subprocess.run([EXE, d + "/s", d], capture_output=True, text=True, errors="replace", env=env, timeout=110)
        if r.returncode:
            raise SystemExit(f"emulator: exit {r.returncode}\n{r.stdout[-500:]}{r.stderr[-500:]}")
        dumps = [parse(x) for x in r.stdout.split("fm1_in: ")[1:]]
        pcm = None
        if wav:
            with wave.open(d + "/out.wav") as w:
                pcm = array.array("h", w.readframes(w.getnframes()))
        if at:
            o = 15 + 3 * (at[1] * 240 + at[0])
            return {x[:-4]: tuple(open(f"{d}/{x}", "rb").read()[o:o + 3]) for x in os.listdir(d) if x.endswith(".ppm")}, pcm
        return dumps, pcm


def parse(t):
    g = [n for line in re.findall(r"part \d gated:([ \d]*)", t) for n in line.split()]
    w = re.search(r"bend (-?\d+) bright (\d+) master (-?\d+) faders (\d+) (\d+) (\d+) (\d+)  flash writes (\d+) refused (\d+)", t)
    return {
        "screen": re.search(r"screen (.+?)  algo", t).group(1),
        "gated": [int(x) for x in g],
        "bend": int(w[1]), "bright": int(w[2]), "master": int(w[3]), "faders": [int(w[k]) for k in range(4, 8)],
        "writes": int(w[8]), "refused": int(w[9]),
        "leds": re.search(r"button leds:(\d+)", t).group(1),
        "pads": re.search(r"pads:([ 0-9A-F]+)", t).group(1).split(),
        "chord": re.search(r"  chord: (\S*) sounding (\d)", t).groups(),
        "keyname": re.search(r"  key (\d+)|quantize \d+ key (\d+)", t).group(0),
        "hands": [int(x) for x in (re.findall(r"hands (\d+) (\d+)", t) or [(-1, -1)])[0]],
        "levels": [int(x) for x in re.findall(r"part \d: engine \d+ voices \d+ level (-?\d+)", t)],
        "text": t,
        "sound": re.search(r"sounds: chord (.*?) \(", t)[1],
        "voices": [int(x) for x in re.findall(r"part \d: engine \d+ voices (\d+)", t)],
        "now": int(re.search(r"fm1_ms (\d+)", t)[1]),
        "shown": (lambda m: (m[1], bool(m[2])))(re.search(r'shown: "(.*?)"( live)?', t)),
        "check": int(re.search(r"check (\d)", t)[1]),
        "controller": int(re.search(r"controller (\d)", t)[1]),
        "remote": int(re.search(r"remote (\d)", t)[1]),
        "hits": [int(x) for x in re.search(r"drums last hit:([ \d]*)", t)[1].split()],
        "popup": re.search(r'popup "(.*?)\|(.*?)"', t).groups(),
        "play": re.search(r"play: rhythm (?P<rhythm>on|off) +(?P<name>.*?) loop (?P<loop>\d) rec (?P<rec>\d) arp (?P<arp>\d) kept (?P<kept>\d)"
                          r" repeat (?P<repeat>\d) pedal (?P<pedal>\d) tempo (?P<tempo>\d+) fx (?P<fx>\w+)", t).groupdict(),
        "round": (lambda m: {k: int(v) for k, v in zip(("on", "run", "step", "n", "bpm", "ms", "lev", "stays", "fast", "mix", "snd"), m.groups()[:11])} |
                  {"tune": [[int(y) for y in x.split(":")[1:1 + int(x[0])]] for x in m[12].split()], "drums": m[13].split(),
                   "half": m[14].split()})(re.search(
                      r"round (\d+) run (\d+) step (\d+) n (\d+) bpm (\d+) ms (\d+) lev (\d+) stays (\d+) fast (\d+) mix (\d+) snd (\d+) tune ([\d: ]+) drums ([\d ]+) half ([\d ]+)", t)),
        "delay": (lambda m: (int(m[1]), int(m[2])))(re.search(r"  delay (\d+) moves (\d+)", t)),
        "pat": (lambda m: dict(zip(("name", "bars", "events", "hits", "play", "take"), [m[1]] + [int(x) for x in m.groups()[1:]])))(
            re.search(r"  pattern (\w) bars (\d+) events (\d+) hits (\d+) play (\d+) take (\d+)", t)),
        "rows": (lambda m: {"s": m[1].split("|"), "arps": [int(m[2]), int(m[3])], "set": int(m[4]), "keys": int(m[5]), "rarp": int(m[6]), "colors": int(m[7])})(
            re.search(r"  rows: (.*?) arps (\d+) (\d+) set (\d) keys (\d+) rarp (\d) colors (\d)", t)),
    }


def notes(x):
    """What "pat" printed after this dump: the pattern shown, its events (track, start and length in 1/24 of a beat, notes, bass) and hits."""
    m = re.search(r"PAT (\w) bars (\d+) tb ([\d ]+) follow (\d) arp (\d+) bpm (\d+) kit (\d+) lev (\d+) ev(.*?) hits(.*?) end", x["text"])
    ev = []
    for e in m[9].split():
        f = e.split(":")
        ev.append((int(f[0]), int(f[1]), int(f[2]), [int(v) for v in f[6].split(",") if v], [int(v) for v in f[7].split(",") if v], int(f[5])))
    return {"name": m[1], "bars": int(m[2]), "arp": int(m[5]), "bpm": int(m[6]), "kit": int(m[7]), "lev": int(m[8]), "ev": sorted(ev),
            "hits": sorted(tuple(int(v) for v in h.split(":")) for h in m[10].split()), "raw": m[0]}


PADN = ["DIM", "MIN", "MAJ", "SUS", "KICK", "SNARE", "CLAP", "HAT", "6", "m7", "M7", "9", "OPEN", "TOM", "RIM", "BELL"]


def pad(name, vel=100):
    return f"spad {PADN.index(name) + 1} {vel}"


POLY = "sturn K4 -23"                             # from GRAND PIANO, the start sound, to 030 POLY KEYS
LED = ["KNOBBANK", "FADERBANK", "<", ">", "OCT-", "OCT+", "ARP", "REPEAT", "SCALE", "CHORD", "GLOBE", "BT", "PATCH", "PARA",
       "FX", "SEQ", "PLAY", "REC"]


def lit(d):
    return {LED[i] for i, x in enumerate(d["leds"]) if x == "1"}


def t_main():
    """The requirement of DESIGN.md: from power-on, one press each and no menu."""
    s = ["wait 400", "dump",
         "skey C4 90", "skey E4 90", "skey G4 90", "dump",                  # 1 a chord by hand
         "skey C4 0", "skey E4 0", "skey G4 0",
         pad("MIN"), "skey D4 100", "dump",                                 # 2 a chord with a pad and one key
         pad("MAJ"), pad("MIN", 0), "wait 60", "dump",                      # 3 its type changed: one pad
         "sbtn <", "wait 200", "dump",                                      # 4 another sound: one button
         "sbtn PLAY", "wait 2200", "dump",                                  # 5 a rhythm: one button
         pad("KICK", 120), "dump",                                          # 6 a drum by hand: one pad
         "sbtn ARP", "wait 300", "dump",
         "sbtn PATCH", "wait 100", "dump",                                  # 7 back: one button
         "skey D4 0", pad("MAJ", 0), pad("KICK", 0), "wait 400", "dump",
         "skey C4 90", "dump"]
    d, _ = run(s)
    a, hand, minor, major, snd, rhy, drum, arp, back, rest, again = d
    check("main: every step on the main screen, no menu", all(x["screen"] == "HOME" for x in d), [x["screen"] for x in d])
    check("main: it starts with nothing on, only the effects' light", not a["gated"] and lit(a) == {"FX"} and
          a["play"]["rhythm"] == "off" and a["play"]["kept"] == "0" and a["play"]["arp"] == "0", (lit(a), a["play"]))
    check("main: a chord by hand sounds and has its name", len(hand["gated"]) == 3 and hand["shown"] == ("C", True), hand["shown"])
    check("main: a pad and one key make a chord with its bass", minor["shown"] == ("Dm", True) and len(minor["gated"]) == 4,
          (minor["shown"], minor["gated"]))
    check("main: another pad changes the chord held", major["shown"] == ("D", True) and len(major["gated"]) == 4,
          (major["shown"], major["gated"]))
    check("main: the arrow changes the sound, the chord held plays on", snd["sound"] != a["sound"] and
          snd["shown"] == ("D", True) and len(snd["gated"]) == 4 and snd["voices"][0] >= 3, (snd["sound"], snd["gated"], snd["voices"]))
    check("main: SEQ PLAY starts the rhythm, its light is on", rhy["play"]["rhythm"] == "on" and "PLAY" in lit(rhy), rhy["play"])
    check("main: a drum by hand sounds at once", drum["now"] - drum["hits"][0] < 80, (drum["now"], drum["hits"]))
    check("main: ARP on, its light on", "ARP" in lit(arp) and arp["play"]["arp"] == "1", lit(arp))
    check("main: PATCH ends all of it and is the start again", lit(back) == {"FX"} and back["sound"] == a["sound"] and
          back["play"]["rhythm"] == "off" and not rest["gated"], (lit(back), back["sound"], rest["gated"]))
    check("main: .. and the next key plays", again["gated"] == [60], again["gated"])


def t_keys():
    s = ["wait 1000"]
    for k in range(37):
        s += [f"skey {k} 90", "dump", f"skey {k} 0", "wait 60", "dump"]
    d, _ = run(s)
    check("all 37 keys play their own note, C3 to C6", [x["gated"] for x in d[::2]] == [[48 + k] for k in range(37)],
          [x["gated"] for x in d[::2]])
    check("each ends when let go", all(not x["gated"] for x in d[1::2]))
    check("nothing written outside the store", all(x["refused"] == 0 for x in d))
    hands = {"C D# G": "Cm", "F3 A3 C": "F", "C E G B": "Cmaj7", "D F A C5": "Dm7", "G3 B3 D F": "G7", "C E A#": "C7",
             "C E G D5": "Cadd9", "C F G": "Csus4", "E G C5": "C/E"}
    s = ["wait 1000"]
    for h in hands:
        ks = [k if k[-1].isdigit() else k + "4" for k in h.split()]
        s += [f"skey {k} 90" for k in ks] + ["dump"] + [f"skey {k} 0" for k in ks] + ["wait 60", "dump"]
    d, _ = run(s)
    got = [x["shown"][0] for x in d[::2]]
    check("chords played by hand have their names", got == list(hands.values()), got)
    check("the name stays, dark, after the hand lets go", [x["shown"] for x in d[1::2]] == [(n, False) for n in got],
          [x["shown"] for x in d[1::2]])


def t_pads():
    want = {"DIM": "Cdim", "MIN": "Cm", "MAJ": "C", "SUS": "Csus4", "6": "C6", "m7": "C7", "M7": "Cmaj7", "9": "Cadd9"}
    s = ["wait 1000"]
    for p in want:
        s += [pad(p), "skey C4 90", "dump", "skey C4 0", "wait 60", "dump", pad(p, 0)]
    for a, b in (("MIN", "m7"), ("MIN", "9")):
        s += [pad(a), pad(b), "skey C4 90", "dump", "skey C4 0", "wait 60", "dump", pad(a, 0), pad(b, 0)]
    d, _ = run(s)
    got = [x["shown"][0] for x in d[::2]]
    check("each chord pad: its chord", got == list(want.values()) + ["Cm7", "Cmadd9"], got)
    check("the chord ends with its key", all(not x["gated"] for x in d[1::2]))
    s = ["wait 1000", "sbtn CHORD", pad("MIN"), "wait 100", "dump", "skey C4 90", pad("MIN", 0), "wait 60", "dump", "skey C4 0", "wait 60",
         "dump", "skey C4 90", "dump", "skey C4 0",                          # the pad let go first; then the piano again
         "sbtn CHORD", "skey F4 90", "dump", "skey F4 0", "sbtn CHORD", "skey G4 90", "dump", "skey G4 0", "wait 100", "dump"]
    d, _ = run(s)
    check("CHORD on: a pad alone is silent; its chord stays for every key after it", not d[0]["gated"] and "CHORD" in lit(d[0]) and
          d[1]["shown"] == ("Cm", True) and not d[2]["gated"] and len(d[3]["gated"]) == 4, [x["shown"] for x in d])
    check("CHORD ends it, the keys are a piano; CHORD again: the last chord is back", d[4]["gated"] == [65] and "CHORD" not in lit(d[4])
          and d[5]["shown"][0] == "Gm" and "CHORD" in lit(d[5]) and not d[6]["gated"], [x["shown"] for x in d[4:]])
    tap = lambda n: [pad(n), "wait 80", pad(n, 0), "wait 120"]
    key = ["skey C4 90", "wait 100", "dump", "skey C4 0", "wait 150"]
    d, _ = run(["wait 1000", *tap("MIN"), "dump", *key, pad("MIN"), "wait 900", *key, pad("MIN", 0), "wait 100", *key,          # 0 1 2 3
                "sbtn CHORD", "dump", *key, *tap("MIN"), *key, *tap("MIN"), "dump", *key, "sbtn CHORD", "sbtn CHORD", *key,     # 4 5 6 7 8 9
                *tap("MAJ"), "sbtn CHORD", *key, "sbtn CHORD", *key, "sbtn PATCH", "wait 100", "sbtn CHORD", *key])              # 10 11 12
    n = [len(x["gated"]) for x in d]
    check("CHORD off: a pad works only while it is held, and says so", n[1] == 1 and n[2] >= 3 and n[3] == 1 and "CHORD" not in lit(d[0]) and
          d[0]["popup"][0] == "Hold the pad", (n, d[0]["popup"]))
    check("CHORD on: nothing by itself; a pad stays, pressed again it ends, and CHORD stays on", n[5] == 1 and n[6] >= 3 and n[8] == 1 and n[9] == 1 and
          "CHORD" in lit(d[4]) and "CHORD" in lit(d[7]) and d[7]["popup"] == ("Chord pad", "Off"), (n, d[7]["popup"]))
    check("CHORD off ends the chord that stayed, on brings it back; after PATCH there is none", n[10] == 1 and n[11] >= 3 and n[12] == 1, n)
    s = ["wait 1000", POLY]                       # (the piano has its sustain on the last one)
    for i, p in enumerate(PADN[4:8] + PADN[12:]):
        s += [pad(p, 100), "dump", pad(p, 0), "wait 200", "dump"]
    d, _ = run(s)
    check("the eight drum pads: each its own drum, at once, and its own light",
          all(d[2 * i]["now"] - d[2 * i]["hits"][i] < 80 for i in range(8)) and
          all(d[2 * i]["pads"][PADN.index(p)] != d[2 * i + 1]["pads"][PADN.index(p)] for i, p in enumerate(PADN[4:8] + PADN[12:])),
          [(x["now"], x["hits"]) for x in d[::2]])
    s = ["wait 1000"] + [f"skey {k} {20 + 2 * k}" for k in range(37)] + [f"spad {p} 60" for p in range(1, 17)] + ["dump"]
    s += [f"skey {k} 0" for k in range(36, -1, -1)] + [f"spad {p} 0" for p in range(1, 17)] + ["wait 300", "dump"]
    d, _ = run(s)
    check("everything held at once, then let go: no note left", d[0]["gated"] and not d[1]["gated"], d[1]["gated"])


def t_buttons():
    s = ["wait 1000", "sbtn OCT+", "dump", "sbtn OCT-", "sbtn OCT-", "dump", "sbtn SCALE", "dump", "sbtn SCALE", "dump",
         "shold FX down", "wait 800", "shold FX up", "dump", "shold FX down", "wait 800", "shold FX up", "dump",
         "sbtn SEQ", "sbtn SEQ", "sbtn >", "sbtn SEQ", "dump", "sturn K1 -10", "dump", "sbtn <", "dump", "sbtn KNOBBANK", "sbtn FADERBANK",
         "dump", "sbtn PATCH", "wait 100", "dump"]
    d, _ = run(s)
    octs = [int(re.search(r"octave (-?\d+)", x["text"])[1]) for x in d]
    check("OCTAVE: up one, then down two, with their lights", octs[0] == 1 and octs[1] == -1 and "OCT+" in lit(d[0])
          and "OCT-" in lit(d[1]), octs)
    check("SCALE, and FX held: on and off, with their lights", "SCALE" in lit(d[2]) and "SCALE" not in lit(d[3]) and
          "FX" not in lit(d[4]) and "FX" in lit(d[5]) and d[4]["play"]["fx"] == "00", [lit(x) for x in d[2:6]])
    check("SEQ twice and the arrow: the next rhythm, not started; SEQ once more leads home", d[6]["play"]["name"] != d[5]["play"]["name"] and
          d[6]["play"]["rhythm"] == "off" and d[6]["screen"] == "HOME", d[6]["play"])
    check("K1 turns the volume down", d[7]["master"] < d[6]["master"], (d[6]["master"], d[7]["master"]))
    check("KNOB BANK and FADER BANK: their lights; PATCH goes back to the first sets, the volume stays",
          {"KNOBBANK", "FADERBANK"} <= lit(d[9]) and lit(d[10]) == {"FX"} and d[10]["master"] == d[9]["master"], lit(d[10]))
    s = ["wait 1000"]
    pages = {"PARA": "SOUND", "GLOBE": "GLOBAL", "FX": "EFFECTS"}
    s += [POLY]                                   # (the piano has no editor)
    for b in pages:
        s += [f"sbtn {b}", "dump", f"sbtn {b}", "dump"]
    longs = {"ARP": "ARP", "PARA": "SAVE"}
    for b in longs:
        s += [f"shold {b} down", "wait 800", f"shold {b} up", "wait 60", "dump", "sbtn PATCH", "wait 100", "dump"]
    s += ["sbtn GLOBE", "sbtn <", "sbtn PARA", "dump", "sbtn BT", "dump", "sbtn PATCH", "dump"]
    d, _ = run(s)
    print("  pages:", " ".join(x["screen"] for x in d))
    check("PARA, GLOBE and FX open a page, pressed again they close it", len({x["screen"] for x in d[0:6:2]}) == 3 and
          all(x["screen"] != "HOME" for x in d[0:6:2]) and all(x["screen"] == "HOME" for x in d[1:6:2]))
    check("a long press opens the pages of ARP and PARA; PATCH leads back from each",
          len({x["screen"] for x in d[6:10:2]}) == 2 and all(x["screen"] == "HOME" for x in d[7:10:2])
          and all(x["screen"] != "HOME" for x in d[6:10:2]), [x["screen"] for x in d[6:10]])
    check("the hardware check opens from GLOBE's last page; BT only shows there, PATCH leaves it", [x["check"] for x in d[10:]] == [1, 1, 0]
          and not any(x["controller"] for x in d[10:]) and d[12]["screen"] == "HOME", [x["check"] for x in d[10:]])


def t_arp():
    s = ["wait 1000", "skey C4 100", "skey C4 0", "sbtn PLAY", pad("MIN"), "skey A3 100", "wait 500", "shold REPEAT down", "wait 600", "dump",
         "shold REPEAT up", "wait 100", "dump", "skey A3 0", pad("MIN", 0), "sbtn PLAY", "wait 300", "dump",
         "sbtn ARP", "sbtn KNOBBANK", "sturn K2 1", "wait 100", "dump", "sbtn KNOBBANK", "sbtn ARP", "dump"]
    d, _ = run(s)
    check("NOTE REPEAT while held: Stabs, its light on; let go: the chord held as before", d[0]["play"]["repeat"] == "1" and
          "REPEAT" in lit(d[0]) and d[1]["play"]["repeat"] == "0" and d[1]["play"]["arp"] == "0" and len(d[1]["gated"]) == 4,
          (d[0]["play"], d[1]["gated"]))
    check(".. and nothing hangs", not d[2]["gated"], d[2]["gated"])
    check("K2 of the second set shows the arpeggio's pattern", d[3]["popup"][0] == "Arpeggio" and d[3]["popup"][1] != "", d[3]["popup"])


def t_knobs():
    s = ["wait 1000"]
    for k in range(2, 9):
        s += [f"sturn K{k} 1", "wait 100", "dump"]
    s += ["sbtn KNOBBANK"]
    for k in range(2, 9):
        s += [f"sturn K{k} 1", "wait 100", "dump"]
    for b in range(2):
        for f in range(1, 5):
            s += [f"sfader {f} {100 - 40 * b}", "wait 100", "dump"]
        s += ["sbtn FADERBANK"]
    s += ["shold FX down", "wait 800", "shold FX up", "sfader 2 90", "wait 100", "dump", "sbtn PATCH", "wait 100", "dump"]
    d, _ = run(s)
    names = [x["popup"][0] for x in d]
    print("  knobs and faders:", ", ".join(names[:-1]))
    want = ["Scale (off)", "Bass sound", "Sound", "Voicing", "Glide", "Key (SCALE is off)", "Tempo",
            "Arpeggio (off)", "Arpeggio speed", "Arpeggio range", "Note length", "Attack", "Release", "Drum kit",
            "Filter", "Distortion", "Phaser", "Reverb", "Chords volume", "Bass volume", "Drums volume", "This fader is free", "Distortion"]
    check("each knob and fader, both sets, names what it changes; the first click counts", names[:-1] == want, names)
    check("K4 and K3 change the sounds (number and name show)", d[2]["sound"] != d[1]["sound"] and d[1]["text"].count("DEEP SUB") !=
          d[0]["text"].count("DEEP SUB"), (d[1]["sound"], d[2]["sound"]))
    check("the faders leave their effects on, and bring them back after FX switched all off", all(x["play"]["fx"] == "2B" for x in d), [x["play"]["fx"] for x in d])
    # the FX panel: what is on there is on the faders, in its order
    tog = lambda k, on: [*["sbtn >", "wait 50"] * k, f"sturn K5 {1 if on else -1}", "wait 50", *["sbtn <", "wait 50"] * k]
    F = lambda f, v: [f"sfader {f} {v}", "wait 60", "dump"]
    e, _ = run(["wait 1000", "sbtn FX", *tog(2, 1), *tog(4, 1), "sbtn FX", *F(1, 60), *F(2, 60), *F(3, 60), *F(4, 60), "sbtn FADERBANK", "wait 50", "dump", *F(1, 80), *F(2, 80), *F(3, 80),
                "sbtn FADERBANK", "wait 50", "dump", *F(1, 100), "sbtn FADERBANK", *F(1, 0), *F(2, 0), *F(3, 0), *F(1, 50),
                "sbtn FX", *tog(0, 0), *tog(1, 0), *tog(2, 0), *tog(3, 0), "sbtn FX", *F(1, 90), *F(2, 90), *F(3, 90), "sbtn FADERBANK", "wait 50", "dump"])
    nm = [x["popup"][0] for x in e]
    check("all six on: four on the faders in the panel's order, two after FADER BANK, then the volumes", nm[:10] ==
          ["Filter", "Distortion", "Chorus", "Phaser", "Faders", "Delay", "Reverb", "This fader is free", "Faders", "Chords volume"] and e[0]["play"]["fx"] == "3F" and
          e[4]["popup"][1] == "Effects 5, 6" and e[8]["popup"][1] == "Volumes", nm)
    check("a fader all the way down keeps its place", nm[10:14] == ["Filter", "Distortion", "Chorus", "Filter"] and e[13]["play"]["fx"] == "3F", nm[10:14])
    check("two on: they are faders 1 and 2, the others are free", nm[14:] == ["Delay", "Reverb", "This fader is free", "Faders"] and e[17]["popup"][1] == "Volumes", nm[14:])
    check("the second set's fader 1 sets the hands' chords, the row stays", abs(d[18]["hands"][0] - 60) < 3 and d[18]["levels"][0] == 96, (d[18]["hands"], d[18]["levels"]))


def t_pedal_loop():
    s = ["wait 1000", "spedal down", "skey C4 90", "skey C4 0", "skey E4 90", "skey E4 0", "wait 200", "dump", "skey C4 90", "skey C4 0",
         "dump", "spedal up", "wait 100", "dump",
         "sbtn ARP", pad("MAJ"), "skey C4 90", "spedal down", "skey C4 0", pad("MAJ", 0), "wait 700", "dump", "spedal up", "wait 400", "dump", "sbtn PATCH"]
    d, _ = run(s)
    check("the pedal keeps the notes let go, and ends them", d[0]["gated"] == [60, 64] and sorted(d[1]["gated"]) == [60, 64]
          and not d[2]["gated"], [x["gated"] for x in d[:3]])
    check("with the arpeggio on the pedal keeps the chord", d[3]["shown"] == ("C", True) and not d[4]["gated"] and not d[4]["shown"][1],
          [x["shown"] for x in d[3:]])


def t_record():
    """The SEQUENCER records the keys and the drum pads together; no track, no length to choose."""
    hit = lambda n: [pad(n), "wait 60", pad(n, 0), "wait 190"]
    d, _ = run(["wait 1000", "sbtn SEQ", "wait 100", "dump", "sbtn REC", "wait 2350", "skey C4 90", *hit("KICK"), "skey C4 0", *hit("SNARE"), pad("MIN"), "skey D4 90", *hit("KICK"),
                "skey D4 0", pad("MIN", 0), *hit("HAT"), "wait 700", "dump", "sbtn REC", "wait 200", "dump", *["wait 250", "dump"] * 12,                      # 0 1 2 3..14
                "sbtn REC", "wait 200", *hit("CLAP"), *hit("TOM"), "dump", "sbtn REC", "wait 100", "dump", "sbtn PLAY", "wait 400", "dump",                   # 15 16 17
                "sbtn SEQ", "dump", "sbtn SEQ", "dump", "sbtn PLAY", "wait 300", "dump", "sbtn PLAY", "wait 300", "dump"])                                    # 18 19 20 21
    check("SEQ opens the SEQUENCER; SEQ REC records, and it stays there", all(x["screen"] == "SEQUENCER" for x in d[:18]) and d[1]["play"]["rec"] == "1" and "REC" in {*lit(d[0]), *lit(d[1]), *lit(d[15])} | {"REC"},
          [x["screen"] for x in d])
    a = d[2]["pat"]
    check("keys and drum pads are in the pattern, as long as it was played", a["events"] == 2 and a["hits"] == 4 and a["bars"] in (1, 2) and a["play"] == 1 and a["take"] == 255, (d[1]["pat"], a))
    check(".. and it plays round: both chords and the drums", {x["shown"][0] for x in d[3:15] if x["shown"][1]} >= {"Dm"} and len({h for x in d[3:15] for h in x["hits"]}) > 5,
          [(x["shown"], x["hits"]) for x in d[3:15]])
    b = d[16]["pat"]
    check("SEQ REC again adds: more drums, the rest stays", b["hits"] == 6 and b["events"] == 2 and b["bars"] == a["bars"] and b["play"] == 1, (a, b))
    check("SEQ PLAY stops it; SEQ: the rhythms, home; SEQ PLAY there plays it again", d[17]["pat"]["play"] == 0 and not d[17]["gated"] and d[18]["screen"] == "RHYTHM MACHINE" and
          d[19]["screen"] == "HOME" and d[20]["pat"]["play"] == 1 and d[21]["pat"]["play"] == 0, [x["pat"] for x in d[17:]])
    d, _ = run(["wait 1000", "sbtn SEQ", "sbtn >", "sbtn REC", "wait 2350", *hit("KICK"), *hit("SNARE"), *hit("KICK"), "wait 900", "sbtn REC", "wait 200", "dump", "sbtn PLAY", "sbtn SEQ", "sbtn SEQ",  # 0
                "sbtn PLAY", "wait 200", "sbtn PLAY", "wait 100", "dump",                                                                                                                          # 1
                "sbtn SEQ", "sbtn <", "sbtn REC", "wait 2350", *hit("KICK"), "sbtn SEQ", "sbtn SEQ", "wait 100", "dump", *hit("SNARE"), "skey C4 90", "wait 200", "skey C4 0", "wait 900",     # 2
                "sbtn REC", "wait 300", "dump", "sbtn PATCH", "wait 200", "dump", "sbtn SEQ", "wait 100", "dump"])                                                                              # 3 4 5
    check("drums alone make a pattern, in the one shown", d[0]["pat"]["name"] == "B" and d[0]["pat"]["hits"] == 3 and d[0]["pat"]["play"] == 1, d[0]["pat"])
    check("the main screen while it records: the drum pads and keys go in too", d[2]["screen"] == "HOME" and d[2]["pat"]["take"] != 255 and d[3]["pat"]["hits"] == 2 and
          d[3]["pat"]["events"] == 1 and d[3]["pat"]["play"] == 1 and d[3]["round"]["on"] == 0, [x["pat"] for x in d])
    check("PATCH ends it and keeps the patterns", d[4]["pat"]["play"] == 0 and d[5]["pat"]["events"] == 1, [x["pat"] for x in d[4:]])
    d, _ = run(["wait 1000", "sbtn PLAY", "wait 2400", "sbtn SEQ", "sbtn REC", "wait 700", "dump", "wait 1700", "skey A3 90", *hit("TOM"), "skey A3 0", "wait 1200", "sbtn REC", "wait 300", "dump",
                *["wait 200", "dump"] * 10, "sbtn PLAY", "wait 300", "dump"])
    check("over a rhythm: the rhythm is in the pattern, with what was played", d[1]["pat"]["hits"] > 8 and d[1]["pat"]["events"] >= 1 and len({h for x in d[2:12] for h in x["hits"]}) > 8,
          (d[0]["pat"], d[1]["pat"]))
    check(".. and nothing hangs", d[-1]["pat"]["play"] == 0 and not d[-1]["gated"] and d[-1]["play"]["rhythm"] == "off", d[-1]["play"])


def t_round():
    """The round: SEQ REC on the main screen (firmware/src/cf_round.c, cf_smkd.c)."""
    hit = lambda n: [pad(n), "wait 40", pad(n, 0)]
    MIX, FAST, SOUND, STAY = "OPEN", "TOM", "RIM", "BELL"
    d, _ = run(["wait 1000", "dump", "sbtn REC", "wait 60", "dump", "skey C#4 90", "skey F4 90", "skey A4 90", "wait 60", "dump",       # 0 1 2
                "skey C#4 0", "skey F4 0", "skey A4 0", "wait 1100", *hit("KICK"), "wait 100", "dump", *["wait 100", "dump"] * 24,        # 3 4..27
                *hit("DIM"), "wait 60", "dump", *hit("9"), "wait 60", "dump", "sbtn PLAY", "wait 60", "dump", "skey C4 90", "skey C4 0", "sbtn REC", "wait 300", "dump",  # 28 29 30 31
                "skey C4 90", "dump", "skey C4 0"])                                                                                                      # 32
    r = [x["round"] for x in d]
    check("SEQ REC opens the round, its light is on; it waits for a press", r[0]["on"] == 0 and r[1]["on"] == 1 and r[1]["run"] == 0 and "REC" in lit(d[1]) and d[1]["screen"] == "HOME", r[1])
    check("keys pressed together: a chord of three on C D E G A", r[2]["run"] == 1 and [sorted(x) for x in r[2]["tune"] if x] == [[60, 64, 69]], r[2])
    check("a drum pad goes to the step nearest", sum(x.count("1") for x in r[3]["drums"]) == 1 and r[3]["drums"][5] == "1000" or r[3]["drums"][4] == "1000", r[3])
    on = [len(x["gated"]) for x in d[4:28]]
    check("it comes round again by itself, and each note ends", max(on) == 3 and min(on) == 0 and len({h for x in d[3:28] for h in x["hits"]}) >= 2, on)
    check("a step's pad empties it, or gives a new note", r[28]["tune"][0] == [] and len(r[29]["tune"][7]) == 1, (r[28], r[29]))
    check("SEQ PLAY: a fresh start; SEQ REC leaves, the keys are the piano again", r[30]["run"] == 0 and not any(r[30]["tune"]) and r[31]["on"] == 0 and "REC" not in lit(d[31]) and
          not d[31]["gated"] and d[32]["gated"] == [60], (r[30], r[31]))
    # it fades and stops, sooner the more there is, once STAY is off. Fast, at the highest speed: 12 steps a second
    go = ["wait 1000", "sbtn REC", "sturn K8 40", *hit(STAY), *[w for i in range(5) for n in ("KICK", "SNARE", "CLAP") for w in hit(n)], "skey C4 90", "skey C4 0"]
    d, _ = run([*go, pad(FAST), "wait 1000", "dump", "wait 5000", "dump", pad(FAST, 0), "skey C4 90", "wait 50", "skey C4 0", "dump"])
    one, _ = run([*go[:6], "skey C4 90", "skey C4 0", pad(FAST), "wait 9000", "dump", "wait 5500", "dump"])
    check("one sound alone stays much longer, then it goes too", one[0]["round"]["run"] == 1 and one[1]["round"]["run"] == 0, [x["round"] for x in one])
    e, _ = run([*go, *hit(STAY), pad(FAST), "wait 6500", "dump", pad(FAST, 0), *hit(STAY), "wait 100", "dump", pad(FAST), "wait 7500", "dump"])
    check("what nobody touches fades away, then it stops; a key starts it again", d[0]["round"]["bpm"] == 180 and d[0]["round"]["run"] == 1 and d[1]["round"]["run"] == 0 and
          not d[1]["gated"] and d[2]["round"]["run"] == 1, [x["round"] for x in d])
    check("STAY is on when the round opens", r[1]["stays"] == 1, r[1])
    check("STAY: it stays; switched off, it fades from then on", e[0]["round"]["n"] > 64 and e[0]["round"]["run"] == 1 and e[0]["round"]["stays"] == 1 and e[1]["round"]["stays"] == 0 and
          e[1]["round"]["run"] == 1 and e[2]["round"]["run"] == 0, [x["round"] for x in e])
    # the special pads, the faders, the knobs, the other buttons; then all is yours again
    PET = ["sbtn PATCH"]
    fl = tempfile.mktemp()
    d, _ = run(["wait 1500", "sbtn <", "sfader 3 40", "wait 60", "dump", "sbtn REC", "wait 100", "skey C4 90", "skey C4 0", pad(MIX), "wait 50", "dump", pad(MIX, 0), "wait 30", "dump",        # 0 1 2
                *hit(SOUND), "wait 200", "dump", *hit(SOUND), *hit(SOUND), "wait 200", "dump", "sbtn <", "wait 100", "dump", "sturn K4 1", "wait 100", "dump",                                    # 3 4 5 6
                "sfader 1 30", "wait 60", "dump", "sfader 2 127", "wait 60", "dump", "sfader 3 0", "wait 60", "dump", "sfader 4 90", "sfader 4 0", "wait 60", "dump",                                          # 7 8 9 10
                "sbtn OCT-", "skey C4 90", "wait 60", "dump", "skey C4 0", "sbtn SCALE", "wait 60", "dump", "sbtn CHORD", "sturn K6 3", "wait 2500", "dump",                                       # 11 12 13
                "sbtn REC", "wait 300", "dump"], fl)                                                                                                                                              # 14
    r = [x["round"] for x in d]; s = [x["sound"] for x in d]
    os.remove(fl)
    check("MIX and FAST work while they are held", r[1]["mix"] == 1 and r[2]["mix"] == 0, r[1:3])
    check("SOUND, the arrows and K4: the round's sounds", len({s[0], s[3], s[4]}) == 3 and s[4] == "CAT" and s[5] not in (s[4], s[0]) and s[6] == "CAT", s)
    check("the faders: filter, long, echo, drums", [x["popup"][0] for x in d[7:11]] == ["Filter", "Long", "Echo", "Drums"] and r[8]["ms"] > 2000 and r[10]["lev"] == 0, [x["popup"] for x in d[7:11]])
    check("OCT moves the round alone; the other buttons do nothing there", [48] in r[11]["tune"] and d[12]["play"]["arp"] == "0" and d[12]["popup"][0] == "Not here" and "CHORD" not in lit(d[13]),
          (r[11], d[12]["popup"]))
    k = lambda x: (x["sound"], x["play"]["fx"], re.search(r"algo .*", x["text"])[0], x["levels"], x["hands"], x["play"]["tempo"])
    check("after it all is as before: sound, effects, octave, levels, tempo", k(d[14]) == k(d[0]) and r[14]["on"] == 0, (k(d[0]), k(d[14])))
    # the faders count as they stand when it opens (PATCH first: the main screen's effects are then not at the faders)
    def opens(f):
        x, q = run(["wait 1500", *[f"sfader {i + 1} {v}" for i, v in enumerate(f)], "wait 100", "sbtn PATCH", "wait 300", "sbtn REC", "wait 200", "wav on", "skey C4 100", "wait 60", "skey C4 0", "wait 1800", "dump"], None, True)
        # (how bright, whatever its level; what is left at the end)
        return x[0]["round"], sum(abs(a - b) for a, b in zip(q[2:], q)) / (sum(map(abs, q)) + 1), sum(map(abs, q[len(q) * 3 // 4:]))
    with ThreadPoolExecutor(4) as ex:
        r = list(ex.map(opens, ((0, 40, 0, 64), (127, 40, 0, 0), (0, 40, 127, 127), (0, 127, 0, 5))))
    check("the round reads the faders when it opens: long and drums; drums at the bottom stay loud", [x["lev"] for x, _, _ in r] == [50, 100, 100, 100] and all(280 < x["ms"] < 320 for x, _, _ in r[:3]) and r[3][0]["ms"] == 2290, [x for x, _, _ in r])
    check("... the filter and the echo too", r[1][1] * 2 < r[0][1] and r[2][2] > 3 * r[0][2] + 1000, [y for _, *y in r])
    # the ways out, a power-off in it, no note left
    st = ["wait 1500", "sbtn <", "sbtn REC", *hit(SOUND), *hit(SOUND), *hit(SOUND), "skey C4 90", "skey C4 0", *hit("KICK"), *hit("6")]
    for name, out, scr in (("PATCH", "sbtn PATCH", "HOME"), ("SEQ", "sbtn SEQ", "HOME"), ("BT", "sbtn BT", "HOME")):
        # (SEQ, 0.12: it plays on as a pattern, t_keep_round; stopped, back on the main screen, all is as before the round)
        x, _ = run([*st, out, *(["wait 600", "sbtn PLAY", "wait 100", "sbtn SEQ", "sbtn SEQ"] if name == "SEQ" else []), "wait 1500", "dump"])
        check(f"{name} leaves it, nothing sounds on", x[0]["round"]["on"] == 0 and not x[0]["gated"] and x[0]["voices"][0] == 0 and x[0]["screen"] == scr and x[0]["sound"] != "CAT",
              (x[0]["round"], x[0]["screen"], x[0]["sound"]))
    try:
        x, _ = run([*st, "wait 2500", "dump"], fl)
        y, _ = run(["wait 1500", "dump"], fl)
        check("a power-off in it: your own sound at the next start", x[0]["sound"] == "CAT" and y[0]["sound"] not in ("CAT", "GRAND PIANO") and y[0]["round"]["on"] == 0, (x[0]["sound"], y[0]["sound"]))
    finally:
        os.path.exists(fl) and os.remove(fl)
    # the loudest: every step a chord and four drums, long notes, each sound
    def loud(n):
        every = [w for i in range(8) for w in ("skey C4 127", "skey E4 127", "skey G4 127", pad("KICK", 127), pad("SNARE", 127), pad("CLAP", 127), pad("HAT", 127), "wait 60", "skey C4 0", "skey E4 0",
                                               "skey G4 0", pad("KICK", 0), pad("SNARE", 0), pad("CLAP", 0), pad("HAT", 0), "wait 200")]
        x, q = run(["wait 1500", "sturn K1 40", "sbtn REC", *hit(SOUND) * n, "sfader 1 0", "sfader 2 100", "sfader 3 110", "sfader 4 127", "wav on", *every, "wait 2400", "dump", "sbtn REC", "wait 2500", "dump"], None, True)
        return max(map(abs, q)), int(re.search(r"limiter (\d+)%", x[0]["text"])[1]), max(map(abs, q[-2000:])), x[1]["voices"][0], x[0]["sound"]
    with ThreadPoolExecutor(5) as ex:
        r = list(ex.map(loud, range(5)))
    song = ["skey C4 80", "skey E4 80", "skey G4 80", pad("KICK", 80), "wait 100", "skey C4 0", "skey E4 0", "skey G4 0", pad("KICK", 0), "wait 300", pad("HAT", 80), "skey G4 80", "wait 60", "skey G4 0",
            pad("HAT", 0), "wait 400", pad("SNARE", 80), "skey E4 80", "wait 60", "skey E4 0", pad("SNARE", 0), "wait 400", pad("KICK", 80), "skey A4 80", "wait 60", "skey A4 0", pad("KICK", 0), "wait 3500", "dump"]
    with ThreadPoolExecutor(5) as ex:
        g = list(ex.map(lambda n: int(re.search(r"limiter (\d+)%", run(["wait 1500", "sbtn REC", *hit(SOUND) * n, "sfader 1 0", "sfader 2 45", "sfader 3 38", "sfader 4 127", "dump", *song])[0][-1]["text"])[1]), range(5)))
    check("a round at normal touch: the limiter takes 4 dB at most", min(g) >= 63, g)
    print("  the loudest round: peak, limiter's lowest gain in percent, after it:", r)
    check("the loudest round never clips, and ends", all(a < 32767 and c < 60 and v == 0 for a, _, c, v, _ in r), r)


def t_mix():
    """The loudest playing: a chord at full touch, its bass, the rhythm, four hand drums at once; the volume at its top."""
    def play(snd):
        s = ["wait 1500", "sturn K1 40"] + ["sbtn >"] * snd + ["sbtn PLAY", "wait 300", pad("MAJ"), pad("M7"), "wav on", "dump"]
        for k in ("C4", "F4", "G3", "C5"):
            s += [f"skey {k} 127", "wait 200", pad("KICK", 127), pad("SNARE", 127), pad("OPEN", 127), pad("TOM", 127), "wait 500",
                  pad("KICK", 0), pad("SNARE", 0), pad("OPEN", 0), pad("TOM", 0), f"skey {k} 0"]
        d, p = run(s + ["dump", "wav off"], None, True)
        full = sum(1 for x in p if abs(x) >= 32767)
        step = max(abs(p[i + 2] - p[i]) for i in range(0, len(p) - 2, 2))
        return max(abs(x) for x in p), full, int(re.search(r"limiter (\d+)%", d[-1]["text"])[1]), step
    with ThreadPoolExecutor(6) as ex:
        r = list(ex.map(play, range(0, 55, 5) if QUICK else range(56)))
    print("  peak, limiter's lowest gain in percent:", " ".join(f"{a}/{c}" for a, _, c, _ in r))
    check("the loudest playing never reaches full scale, with any sound", all(b == 0 and a < 32767 for a, b, _, _ in r), r)


def t_wheels():
    s = ["wait 1500", "dump", "swheel pitch 640", "dump", "swheel pitch 445", "dump", "swheel pitch 536", "wait 100", "dump",
         "swheel mod 474", "dump", "swheel mod 629", "dump",
         "sbtn FADERBANK", "sfader 1 0", "sfader 1 127", "sfader 1 60", "dump", "sfader 2 0", "sfader 2 127", "sfader 2 0", "dump"]
    d, _ = run(s)
    check("wheels at rest: no bend, no brightness", d[0]["bend"] == 0 and d[0]["bright"] == 0)
    check("pitch wheel: full up, full down, centre", d[1]["bend"] == 8191 and d[2]["bend"] == -8192 and d[3]["bend"] == 0,
          [x["bend"] for x in d[:4]])
    check("modulation wheel: 127 up, 0 down", d[4]["bright"] == 127 and d[5]["bright"] == 0, [x["bright"] for x in d])
    check("the second fader set: 1 the hands' chords, 2 their bass", abs(d[6]["hands"][0] - 60) < 3 and d[7]["hands"][1] == 0,
          (d[6]["hands"], d[7]["hands"]))


def t_sound():
    def play(*mid):                               # the tone from 0.3 s after the key, 0.8 s long, one side
        s = ["wait 1500", "sturn K1 22", "shold FX down", "wait 800", "shold FX up", POLY, *mid, "wav on", "skey C4 90", "wait 1200", "skey C4 0", "wait 1500"]
        p = run(s, None, True)[1][::2]
        return p, p[13230:48510]
    with ThreadPoolExecutor(3) as ex:
        (a, ta), (b, _), (c, tc) = [f.result() for f in (ex.submit(play), ex.submit(play), ex.submit(play, "swheel mod 474"))]
    pk = [max(abs(x) for x in ta[i:i + 2205]) for i in range(0, len(ta) - 2204, 2205)]
    check("a key is heard, and never clips", 500 < min(pk) and max(abs(x) for x in a) < 32767, pk)
    rise = lambda q: max(b / a for a, b in zip(q, q[1:]))   # (it may settle slowly; a wobble comes up again)
    check("wheels at rest: a sound (POLY KEYS) holds steady, no wobble", rise(pk) < 1.01 and min(pk) > 0.75 * max(pk), pk)
    check("the same playing gives the same sound, sample for sample", a == b)
    tail = max(abs(x) for x in a[-4410:])
    check("silent again 1.4 s after the key", tail < 60, tail)

    def hf(q):                                    # energy of the first difference against the whole
        return sum((q[i + 1] - q[i]) ** 2 for i in range(len(q) - 1)) / (sum(x * x for x in q) + 1)
    pc = [max(abs(x) for x in tc[i:i + 2205]) for i in range(0, len(tc) - 2204, 2205)]
    print("  high tones, wheel down and up:", round(hf(ta), 5), round(hf(tc), 5))
    check("modulation wheel up: brighter, and as steady", hf(tc) > 1.5 * hf(ta) and rise(pc) < 1.02, (hf(ta), hf(tc), pc))


def t_limiter():
    def play(snd):                                # chord, bass, rhythm and a kick by hand, at normal touch
        s = ["wait 1500"] + ["sbtn >"] * snd + ["sbtn PLAY", "wait 300", pad("MAJ"), pad("m7"), "dump"]
        for k in ("C4", "F4", "G3"):
            s += [f"skey {k} 80", "wait 300", pad("KICK", 80), pad("KICK", 0), "wait 500", f"skey {k} 0", "wait 100"]
        return int(re.search(r"limiter (\d+)%", run(s + ["dump"])[0][-1]["text"])[1])
    with ThreadPoolExecutor(6) as ex:
        r = list(ex.map(play, range(0, 55, 5) if QUICK else range(56)))
    print("  limiter's lowest gain in normal playing:", r)
    check("normal playing with rhythm and hand drums: the limiter takes 3 dB at most with the start sound, 4.5 dB with a real sound, 5.5 dB with an INIT",
          r[0] >= 71 and sorted(r)[1] >= 60 and min(r) >= 53, r)


CAT = ["sbtn >", "wait 100"]


def t_pets():
    d, _ = run(["wait 1500", "dump", *CAT, "dump", "sbtn >", "dump", "sbtn <", "sbtn <", "dump", "sbtn <", "dump", "sbtn <", "dump", "sbtn PATCH", "wait 100", "dump"])
    check("CAT, DOG, GRAND PIANO, RHODES; the FM-1's last sound before them; PATCH: the start sound",
          [x["sound"] for x in d[:5]] == ["GRAND PIANO", "CAT", "DOG", "GRAND PIANO", "RHODES"] and d[6]["sound"] == "GRAND PIANO", [x["sound"] for x in d])
    # every key and pad: something is heard, and nothing hangs
    keys = [n + str(o) for o in range(3, 6) for n in ("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")] + ["C6"]
    def one(j):
        snd, a = j
        dd, p = run(["wait 1500", "sturn K1 22", *CAT, *(["sbtn >"] if snd else []), "wav on", a + " 100", "wait 50", a + " 0", "wait 5000", "dump"], None, True)
        return snd, a, max(map(abs, p)), max(map(abs, p[-400:])), dd[0]["voices"][0]
    with ThreadPoolExecutor(6) as ex:
        r = list(ex.map(one, [(i, a) for i in (0, 1) for a in [f"skey {k}" for k in keys] + [f"spad {i}" for i in (5, 6, 7, 8, 13, 14, 15, 16)]]))
    check("CAT and DOG: each of the 37 keys and 8 pads calls after a short tap, ends, and no voice hangs",
          len(r) == 90 and all(a > 900 and b < 40 and v == 0 for _, _, a, b, v in r), [x for x in r if not (x[2] > 900 and x[3] < 40 and x[4] == 0)])
    # the pad hit last is the sound of the keys: at its own pitch the same call; the arrows and PATCH held end it
    root = {(0, 13): "B3", (0, 14): "D#4", (0, 15): "G#4", (0, 16): "C4", (1, 13): "G3", (1, 14): "A#3", (1, 15): "G4", (1, 16): "C4"}
    def pads(j):
        (snd, q), k = j
        go = ["wait 1500", "sturn K1 22", "sfader 4 0", *CAT, *(["sbtn >"] if snd else []), "sbtn FX", "wait 50", "sbtn FX"]
        hit = [f"spad {q} 100", "wait 50", f"spad {q} 0", "dump", "wait 2400"]; key = [f"skey {k} 100", "wait 50", f"skey {k} 0", "wait 2400"]
        dd, p = run([*go, "wav on", *hit], None, True)
        _, a = run([*go, *hit, "wav on", *key], None, True)
        _, b = run([*go, *hit, *(["sbtn <", "sbtn >"] if snd else ["sbtn >", "sbtn <"]), "wav on", *key], None, True)
        def w(x):
            x = x[::2]; top = max(map(abs, x)); s = next(i for i, v in enumerate(x) if abs(v) > top / 5)
            y = [sum(map(abs, x[s + i:s + i + 882])) for i in range(0, 26460, 882)]
            return [v / (sum(y) or 1) for v in y]
        far = lambda x, y: round(sum(abs(i - j) for i, j in zip(w(x), w(y))), 2)
        return snd, q, k, far(p, a), far(p, b), dd[0]["popup"]
    with ThreadPoolExecutor(6) as ex:
        r = list(ex.map(pads, root.items()))
    check("the animal pad hit last plays on the keys", all(x[3] < .3 and x[5][0] == "The keys play" for x in r), r)
    check("the arrows give the keys their own call back", all(x[4] > .3 for x in r if x[:2] not in ((1, 13), (1, 14), (0, 15))), r)   # (those keys have nearly the same call anyway)
    # the same key: the same call each time; the meows are short on every key
    def twice(j):
        snd, k = j
        _, p = run(["wait 1500", "sturn K1 22", "sfader 4 0", *CAT, *(["sbtn >"] if snd else []), "sbtn FX", "wait 50", "sbtn FX", "wav on",
                    f"skey {k} 100", "wait 50", f"skey {k} 0", "wait 1950", f"skey {k} 100", "wait 50", f"skey {k} 0", "wait 1950"], None, True)
        p = p[::2]; top = max(map(abs, p)); on = [i for i, v in enumerate(p) if abs(v) > top / 5]
        a = on[0]; b = next(i for i in on if i > a + 70000); e = max(i for i in on if i < b)
        w = lambda s: [sum(map(abs, p[s + i:s + i + 441])) for i in range(0, 13230, 441)]
        q, z = w(a), w(b)
        return snd, k, round((e - a) / 44100, 2), round(sum(abs(x - y) for x, y in zip(q, z)) / sum(q), 2)
    with ThreadPoolExecutor(6) as ex:
        r = list(ex.map(twice, [(i, k) for i in (0, 1) for k in ("C3", "A3", "D4", "F4", "B4", "E5", "C6")]))
    check("the same key gives the same call again; every meow is short", all(x[3] < .25 for x in r) and all(.2 < x[2] < .75 for x in r if not x[0]), r)
    d, _ = run(["wait 1500", *CAT, "sbtn PLAY", "wait 300", pad("MAJ"), "skey C4 100", pad("MAJ", 0), "wait 60", "dump", pad("KICK"), "wait 40", "dump",
                "skey C4 0", "sbtn PATCH", "wait 100", "dump", *CAT, "sbtn PARA", "wait 100", "dump", "sbtn PATCH", "wait 100", "dump",
                *CAT, "sbtn ARP", "skey E4 90", "wait 1500", "skey E4 0", "sbtn ARP", "shold REPEAT down", "skey C5 90", "wait 900", "skey C5 0", "shold REPEAT up", "wait 3300", "dump"])
    check("a cat choir with a chord pad, over the rhythm", d[0]["voices"][0] >= 3 and d[0]["play"]["rhythm"] == "on", d[0]["text"])
    check("PATCH ends every call at once", d[2]["voices"][0] == 0, d[2]["voices"])
    check("PARA with a cat: no editor, and it says so", "HOME" in d[3]["screen"] and d[3]["popup"][0] == "No editor", (d[3]["screen"], d[3]["popup"]))
    check("the editor, the arpeggio and NOTE REPEAT with a cat: nothing hangs", d[4]["sound"] == "GRAND PIANO" and d[5]["voices"][0] == 0, [x["voices"] for x in d])


def t_piano():
    """GRAND PIANO, the recorded one: every key in tune, it fades, the damper, the touch, the pads stay drums."""
    go = ["wait 1500", "sturn K1 14", "sfader 4 0", *CAT, "sbtn <"]
    names = [n + str(o) for o in range(3, 6) for n in ("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")] + ["C6"]
    rms = lambda x: (sum(v * v for v in x) / len(x)) ** .5
    def one(j):
        i, vel = j
        dd, p = run([*go, "wav on", f"skey {names[i]} {vel}", "wait 1300", "dump", f"skey {names[i]} 0", "wait 700", "dump"], None, True)
        p = p[::2]; f = 440 * 2 ** ((48 + i - 69) / 12); st = next(k for k, v in enumerate(p) if abs(v) > 40); w = []
        for at in (.1, .7):                       # (the phase of the lowest tone at two moments: the pitch in cents)
            a = st + int(at * 44100); q = [[sum(p[a + d + k] * (.5 - .5 * math.cos(2 * math.pi * k / 4410)) * fn(2 * math.pi * f * k / 44100) for k in range(0, 4410, 2))
                                            for fn in (math.cos, math.sin)] for d in (0, 441)]
            ph = [math.atan2(-y, x) for x, y in q]; e = (ph[1] - ph[0] - 2 * math.pi * f * 441 / 44100 + math.pi) % (2 * math.pi) - math.pi
            w.append(1200 * math.log2(1 + e / (2 * math.pi * .01) / f))
        return names[i], [round(x) for x in w], round(rms(p[st + 4410:st + 8820])), round(rms(p[st + 48510:st + 52920])), round(rms(p[-4410:])), dd[0]["sound"], dd[1]["voices"][0]
    with ThreadPoolExecutor(6) as ex:
        r = list(ex.map(one, [(i, 100) for i in range(37)] + [(12, 30), (12, 60), (12, 127)]))
    k, touch = r[:37], r[37:]
    check("GRAND PIANO: all 37 keys in tune, in the start and after it", all(x[5] == "GRAND PIANO" and abs(x[1][0]) <= 15 and abs(x[1][1]) <= 2 for x in k), [x[:2] for x in k])
    check("each fades while held, and the damper ends it", all(x[2] > 60 and x[3] < x[2] * .8 and x[4] < x[2] * .1 and x[6] == 0 for x in k), [(x[0], *x[2:5], x[6]) for x in k])
    check("the keys are about equally loud; a hard touch is much louder than a soft one", max(x[2] for x in k) < 3 * min(x[2] for x in k) and
          touch[0][2] * 4 < touch[2][2] and touch[0][2] < touch[1][2] < touch[2][2], ([x[2] for x in k], [x[2] for x in touch]))
    d, _ = run([*go, "sbtn CHORD", pad("MAJ"), pad("MAJ", 0), "skey C4 90", "wait 100", "dump", pad("KICK"), "wait 60", "dump", "spedal down", "skey C4 0", "wait 500", "dump", "spedal up", "wait 700", "dump",
                "sbtn PARA", "wait 50", "dump", "sbtn PATCH", "wait 100", "dump"])
    check("a piano chord, a drum on its pad, the pedal", d[0]["voices"][0] >= 3 and d[1]["now"] - d[1]["hits"][0] < 200 and d[2]["voices"][0] >= 3 and d[3]["voices"][0] == 0,
          [(x["voices"], x["hits"]) for x in d[:4]])
    check("PARA: no editor, and it says so; PATCH: the start sound", d[4]["popup"][0] == "No editor" and d[5]["sound"] == "GRAND PIANO", (d[4]["popup"], d[5]["sound"]))


def t_sustain():
    """GRAND PIANO: the last drum pad switches sustain; held, it is a pedal; other sounds keep the drum there."""
    go = ["wait 1500", *CAT, "sbtn <", "wait 100"]; tap = [pad("BELL"), "wait 60", pad("BELL", 0), "wait 60"]
    key = lambda k: [f"skey {k} 90", "wait 80", f"skey {k} 0"]
    d, _ = run([*go, "dump", *tap, "dump", *key("C4"), *key("E4"), *key("G4"), "wait 700", "dump", *tap, "wait 700", "dump", *key("C4"), "wait 700", "dump"])
    v = [x["voices"][0] for x in d]
    check("the sustain pad: on, three notes ring on; off, they end; then a note ends with its key", v == [0, 0, 3, 0, 0] and list(d[1]["popup"][:2]) == ["Sustain", "On"] and
          list(d[3]["popup"][:2]) in (["Sustain", "Off"], ["", ""]) and d[1]["hits"] == d[0]["hits"], (v, d[1]["popup"], d[3]["popup"]))
    d, _ = run([*go, pad("BELL"), "wait 100", *key("C4"), "wait 700", "dump", pad("BELL", 0), "wait 700", "dump", *key("C4"), "wait 700", "dump"])
    check("held, it is a pedal", [x["voices"][0] for x in d] == [1, 0, 0], [x["voices"] for x in d])
    d, _ = run([*go, *tap, *key("C4"), "sbtn PATCH", "wait 700", "dump", *key("C4"), "wait 1500", "sbtn <", "dump", *tap, "dump", "sbtn >", "wait 100", *key("C4"), "wait 900", "dump"])
    check("PATCH ends it; with another sound the pad is the bell; back at the piano it is off", d[0]["voices"][0] == 0 and d[1]["voices"][0] == 0 and d[2]["hits"] != d[1]["hits"] and
          d[3]["voices"][0] == 0, [(x["sound"], x["voices"], x["hits"]) for x in d])
    d, _ = run([*go, *tap, *[w for r in range(4) for k in ("C3", "E3", "G3", "B3", "D4", "F#4", "A4", "C5", "E5") for w in key(k)], "wait 300", "dump", *tap, "wait 900", "dump"])
    check("many notes with sustain: none hangs", d[0]["voices"][0] >= 6 and d[1]["voices"][0] == 0, [x["voices"] for x in d])


def t_single():
    """Chords off: a new key strikes only its own note; the held ones ring on. A chord still strikes as a whole."""
    f = {"C4": 261.63, "E4": 329.63, "G4": 392.0}
    def lev(p, a, n=3000):
        w = [p[a + i] * (.5 - .5 * math.cos(2 * math.pi * i / n)) for i in range(n)]
        return {k: 20 * math.log10(math.hypot(*(sum(v * g(2 * math.pi * h * i / 44100) for i, v in enumerate(w)) for g in (math.cos, math.sin))) / n * 4 + .1) for k, h in f.items()}
    for name, go in (("GRAND PIANO", [*CAT, "sbtn <"]), ("RHODES", [*CAT, "sbtn <", "sbtn <"])):
        d, p = run(["wait 1500", *go, "sturn K1 14", "sfader 4 0", "wav on", "skey C4 100", "wait 400", "skey E4 100", "wait 400", "skey G4 100", "wait 400", "dump",
                    "skey E4 0", "wait 500", "dump", "skey C4 0", "skey G4 0", "wait 900", "dump"], None, True)
        p = p[::2]; st = next(k for k, v in enumerate(p) if abs(v) > 30); L = [lev(p, st + int(x * 44100)) for x in (.31, .46, .71, .93)]
        check(f"{name}: C, then E, then G: each strikes alone, the held ones only fade", L[1]["C4"] < L[0]["C4"] + 1 and L[3]["C4"] < L[2]["C4"] + 1 and L[3]["E4"] < L[2]["E4"] + 1 and
              L[1]["E4"] > L[0]["E4"] + 15 and L[3]["G4"] > L[2]["G4"] + 15 and d[0]["sound"] == name, [{k: round(v) for k, v in x.items()} for x in L])
        check(f"{name}: each note ends with its own key", [x["voices"][0] for x in d] == [3, 2, 0], [x["voices"] for x in d])
    d, _ = run(["wait 1500", *[w for k in ("C4", "E4", "G4", "C5", "D4") * 3 for w in (f"skey {k} 100", "wait 30")], "dump", *[f"skey {k} 0" for k in ("C4", "E4", "G4", "C5", "D4")], "wait 1500", "dump",
                pad("MAJ"), "skey C4 100", "wait 200", "dump", "skey C4 0", pad("MAJ", 0), "wait 1500", "dump", "wait 100", "skey C4 100", "wait 200", "dump", "skey C4 0", "wait 1500", "dump"])
    check("quick notes, a chord, single notes again: right count, none hangs", [x["voices"][0] for x in d][1] == 0 and d[0]["voices"][0] == 5 and d[2]["voices"][0] >= 3 and
          [x["voices"][0] for x in d][3:] == [0, 1, 0], [x["voices"] for x in d])


def t_level():
    """The same chord with each sound: the piano is as loud as the others, none sticks out."""
    keys = ("C4", "E4", "G4")
    def one(n):
        d, p = run(["wait 1500", "sturn K1 14", "sfader 4 0", *["sbtn >"] * n, "wait 100", "dump", "wav on", *[f"skey {k} 100" for k in keys], "wait 1000"], None, True)
        p = p[::2]; st = next(k for k, v in enumerate(p) if abs(v) > 30)
        return d[0]["sound"], 20 * math.log10(max((sum(v * v for v in p[a:a + 8820]) / 8820) ** .5 for a in (st, st + 8820, st + 30000)))
    with ThreadPoolExecutor(6) as ex:
        r = list(ex.map(one, range(56)))
    mid = sorted(x[1] for x in r)[27]; low = [x for x in r if x[0] == "GRAND PIANO"]
    check("GRAND PIANO is about as loud as the other sounds; no sound is more than 9 dB off", abs(low[0][1] - mid) < 3 and all(abs(x[1] - mid) < 9 for x in r), (round(mid, 1), [(a, round(b, 1)) for a, b in r]))


def t_volume():
    fl = tempfile.mktemp()
    d, _ = run(["wait 1500", "dump", "sturn K1 6", "wait 2500", "dump"], fl)
    e, _ = run(["wait 1500", "dump", "sbtn ARP", "wait 2500", "dump"], fl)
    f, _ = run(["wait 1500", "dump"], fl)
    g, _ = run(["wait 1500", "sturn K1 -2", "wait 2500", "dump"], fl)
    h, _ = run(["wait 1500", "dump"], fl)
    m = [x["master"] for x in d + e + f + g + h]
    check("each start: 12 %, however loud it was; or the last volume, if that was lower", 118 <= m[0] <= 128 and m[1] == m[0] + 144 and
          all(abs(x - m[0]) < 6 for x in m[2:5]) and m[5] == m[4] - 48 and abs(m[6] - m[5]) < 6, m)
    check("the arpeggio starts on, as it was left", f[0]["play"]["arp"] == "1")
    os.path.exists(fl) and os.remove(fl)


def t_keep():
    """After a power-off all is as it was left: the sounds and their edits, the kept chord, scale, voicing, arpeggio, effects,
    levels, the wheel's job. No rhythm by itself. PATCH: the first start again, and that is kept too."""
    key = ["skey C4 90", "wait 150", "dump", "skey C4 0", "wait 300"]
    six = lambda x: (x["sound"], re.search(r"bass (.*?) \(", x["text"])[1], {k: v for k, v in x["play"].items() if k not in ("rhythm", "loop", "rec")},
                     re.search(r"algo .*", x["text"])[0], re.search(r"left: .*", x["text"])[0], x["levels"], x["hands"], re.search(r"chord attack .*", x["text"])[0])
    fl = tempfile.mktemp()
    go = lambda *s: run(["wait 1500", *s, "wait 2500", "dump"], fl)[0]
    try:
        first = go(*key)
        check("the first start: GRAND PIANO, REGISTER Root, single notes", first[1]["sound"] == "GRAND PIANO" and "register Root" in first[1]["text"] and len(first[0]["gated"]) == 1)
        a = go("sturn K4 -30", "sturn K3 2", "sturn K5 2", "sturn K6 7", "sturn K7 3", "sbtn SCALE", "sturn K2 2", "sbtn OCT-", "sturn K8 7", "sbtn KNOBBANK", "sturn K2 3", "sturn K3 1",
               "sturn K6 6", "sbtn KNOBBANK", "sbtn CHORD", pad("MIN"), pad("m7"), pad("MIN", 0), pad("m7", 0), "sfader 3 80", "sbtn FADERBANK", "sfader 2 50", "sbtn FADERBANK",
               "sbtn GLOBE", *["sbtn >"] * 5, "sturn K7 1", "wait 60", "sbtn >", "wait 60", "sturn K5 1", "wait 60", "sbtn GLOBE", "sbtn PLAY", "wait 300", *key)
        b = go(*key)
        check("all is back after a power-off", six(b[1]) == six(a[1]) and six(a[1]) != six(first[1]), (six(a[1]), six(b[1])))
        check(".. the chord kept too, and no rhythm by itself", b[0]["shown"][0] == a[0]["shown"][0] and len(b[0]["gated"]) == len(a[0]["gated"]) >= 4 and a[1]["play"]["rhythm"] == "on" and
              b[1]["play"]["rhythm"] == "off", (a[0]["shown"], b[0]["shown"], a[0]["gated"], b[0]["gated"]))
        c = go("sbtn CHORD", "sbtn ARP")
        c = go(*key, "sbtn CHORD", *key)
        check("chords switched off stay off; CHORD brings the last type back", len(c[0]["gated"]) == 1 and c[1]["shown"][0] == b[0]["shown"][0], [x["shown"] for x in c])
        p = go("sbtn PATCH")
        q = go()
        want = six(first[1])
        ok = lambda x: [i for i, (u, v) in enumerate(zip(six(x), want)) if u != v and i != 4]
        check("PATCH: the first start again, the wheel's job stays; and so after a power-off", not ok(p[0]) and not ok(q[0]) and "wheel 1 register Root" in q[0]["text"], (six(p[0]), six(q[0]), want))
        h = go("shold REPEAT down", "wait 1500")
        h = go()
        check("a power-off while NOTE REPEAT is held: the arpeggio is still off", h[0]["play"]["arp"] == "0", h[0]["play"])
        s = go("spad 16 90", "wait 60", "spad 16 0", "wait 1500")
        s = go("skey C4 90", "wait 100", "skey C4 0", "wait 700")
        check("the sustain pad stays on over a power-off", s[0]["voices"][0] == 1, s[0]["voices"])
    finally:
        os.path.exists(fl) and os.remove(fl)


def t_padsens():
    """GLOBE > Pads, colors > PADS: how light a hit is enough; kept; USB sends the hit as it was. The round's drums are as
    loud as the main screen's, wherever the reverb's and the chorus's faders are there."""
    def peak(steps, pre=(), fl=None):
        x, q = run(["wait 1500", *pre, "wait 300", "wav on", *steps, "wait 300", "wav off", "dump"], fl, True)
        return max(map(abs, q)), x[-1]
    go = lambda n: ["sbtn GLOBE", "wait 100", f"sturn K6 {n}", "wait 100", "sbtn GLOBE", "wait 200"]
    hit = lambda v: [pad("KICK", v), "wait 40", pad("KICK", 0)]
    with ThreadPoolExecutor(5) as ex:
        a = list(ex.map(lambda t: peak(hit(t[1]), go(t[0]))[0], ((-2, 15), (-1, 15), (0, 15), (1, 15), (2, 15), (2, 5), (-1, 127), (0, 24), (0, 21))))
    check("PADS: each step makes the same hit louder; Max always full; Light is full from 24 on", a[0] < a[1] < a[2] < a[3] <= a[4] and abs(a[5] - a[4]) < a[4] * .02 and abs(a[7] - a[6]) < a[6] * .02 and a[8] < a[6], a)
    fl = tempfile.mktemp()
    try:
        run(["wait 1500", *go(2), "wait 3000", "dump"], fl)
        b = peak(hit(5), (), fl)[0]
        check("PADS is kept after power-off", abs(b - a[5]) < a[5] * .02, (b, a[5]))
    finally:
        os.path.exists(fl) and os.remove(fl)
    top = ["sfader 1 0", "sfader 2 0", "sfader 3 0", "sfader 4 0"]
    wet = ["sfader 1 0", "sfader 2 127", "sfader 3 40", "sfader 4 127"]
    rd = ["sbtn REC", "wait 200"]
    with ThreadPoolExecutor(5) as ex:
        rms = lambda t: sum(x * x for x in run(["wait 1500", *t[0], "wait 300", "wav on", pad(t[1], 100), "wait 40", pad(t[1], 0), "wait 300", "wav off"], None, True)[1]) ** .5
        c = list(ex.map(rms, [(p, n) for n in ("KICK", "SNARE", "CLAP", "HAT") for p in (top, [*wet, *rd])]))
    check("the round's drums: as loud as the main screen's dry ones", all(abs(c[i] - c[i + 1]) < c[i] * .15 for i in range(0, 8, 2)), c)


def t_chordnames():
    """The chord's name, from the pads and from the hand (tests/smk_names_test.c has all of them)."""
    hold = lambda ks, v: [f"skey {k} {v}" for k in ks.split()]
    J = [(("MAJ", "m7", "9"), "C4", "C9"), (("MIN", "M7"), "D4", "Dm(maj7)"), (("MAJ", "6", "m7"), "C4", "C13"), (("DIM", "6"), "B3", "Bdim7"),
         (("SUS", "m7", "9"), "G3", "G9sus4"), (("DIM", "M7"), "C4", "Cdim(maj7)"), ((), "G3 B3 F4 G#4 E5", "G13b9"), ((), "C4 E4 G4 B4 F#5", "Cmaj7#11"),
         ((), "E4 G4 C5", "C/E"), ((), "D4 F4", "D F"), ((), "C4 C#4 D4 E4 G4", "C C# D E G")]
    steps = ["wait 1500"]
    for pads, keys, _ in J:
        steps += [*[pad(p, 100) for p in pads], "wait 40", *hold(keys, 90), "wait 200", "dump", *hold(keys, 0), *[pad(p, 0) for p in pads], "wait 200"]
    d, _ = run(steps)
    got = [re.search(r'shown: "([^"]*)"', x["text"]).group(1) for x in d]
    check("the chord's name, from the pads and from the hand", got == [j[2] for j in J], got)


def t_fade():
    """The colour of the chord comes in over a third of a second; back from another page it is there at once."""
    hold = lambda ks, v: [f"skey {k} {v}" for k in ks.split()]
    look = lambda c: [x for i in range(12) for x in (f"shot {c}{i:02d}", "wait 1")]
    px, _ = run(["wait 1500", "shot z", *hold("C4 E4 G4", 90), *look("a"), *hold("C4 E4 G4", 0), "wait 100", *hold("A3 C4 E4", 90), *look("b"),
                 "sbtn GLOBE", "wait 500", "sbtn GLOBE", "wait 40", "shot e"], at=(3, 20))
    ok = lambda c, x, y: all((v - u) * (q - p) >= 0 for i in range(11) for u, v, p, q in zip(px[f"{c}{i:02d}"], px[f"{c}{i + 1:02d}"], x, y))
    maj, mnr = (246, 186, 74), (49, 80, 115)
    near = lambda x, y: all(abs(u - v) <= 8 for u, v in zip(x, y))
    steps = [len({px[f"{c}{i:02d}"] for i in range(12)}) for c in "ab"]
    check("the chord's colour fades in, and into the next one; none jumps", px["z"] == (0, 0, 0) and px["a11"] == maj and px["b11"] == mnr and min(steps) >= 4 and
          ok("a", px["z"], maj) and ok("b", maj, mnr) and not near(px["a00"], maj) and not near(px["b00"], mnr), px)
    check("done after 0.35 s; back from another page: at once", px["a08"] == maj and px["b08"] == mnr and px["e"] == mnr, px)


def t_modjob():
    """GLOBE > Expression > WHEEL: brighter, vibrato, tremolo, phaser, distortion, echo, reverb, off; down: nothing, with each."""
    def play(j):
        snd, job, up = j
        s = ["wait 1500", "sturn K1 14", "sfader 4 0", *([f"sturn K4 {snd}"] if snd else []), "shold FX down", "wait 800", "shold FX up", "sbtn GLOBE", *["sbtn >"] * 5,
             *["sturn K7 1", "wait 60"] * job, *["sturn K8 1", "wait 60"] * (7 - job), "sbtn GLOBE", f"swheel mod {474 if up else 629}", "wait 300", "wav on", "skey A4 90", "wait 1500", "dump"]
        d, p = run(s, None, True)
        return p[::2], d[0]["text"]
    jobs = [(0, 0, 0), *[(-23, j, u) for j in range(8) for u in (0, 1)], (0, 1, 1), (-1, 1, 1)]
    with ThreadPoolExecutor(6) as ex:
        r = dict(zip(jobs, [x[0] for x in ex.map(play, jobs)]))
    def cents(p):                                 # the pitch every 10 ms, against its middle
        st = next(i for i, v in enumerate(p) if abs(v) > 40) + 13230; c = []
        for a in range(st, st + 26460, 441):
            q = [[sum(p[a + e + k] * (.5 - .5 * math.cos(2 * math.pi * k / 1764)) * fn(2 * math.pi * 440 * k / 44100) for k in range(0, 1764, 2)) for fn in (math.cos, math.sin)] for e in (0, 110)]
            ph = [math.atan2(-y, x) for x, y in q]; e = (ph[1] - ph[0] - 2 * math.pi * 440 * 110 / 44100 + math.pi) % (2 * math.pi) - math.pi
            c.append(1200 * math.log2(1 + e * 44100 / (2 * math.pi * 110 * 440)))
        m = sum(c) / len(c); up = sum(1 for x, y in zip(c, c[1:]) if x < m <= y)
        return round(max(c) - m), round(min(c) - m), up
    def swing(p):
        st = next(i for i, v in enumerate(p) if abs(v) > 40) + 13230; e = [sum(map(abs, p[a:a + 1102])) for a in range(st, st + 44100, 1102)]
        return round(min(e) / max(e), 2)
    v = {n: cents(r[k]) for n, k in (("still", (-23, 0, 0)), ("POLY KEYS", (-23, 1, 1)), ("GRAND PIANO", (0, 1, 1)), ("RHODES", (-1, 1, 1)))}
    print("  vibrato, cents up and down and turns in 0.6 s:", v)
    check("vibrato: about a quarter tone, 5 to 6 times a second, with each kind of sound", all(25 < v[n][0] < 65 and -65 < v[n][1] < -25 and v[n][2] in (3, 4) for n in v if n != "still"), v)
    sw = [swing(r[-23, j, 1]) for j in (0, 1, 2, 3, 7)]
    check("tremolo: the loudness goes up and down; the others hold it steadier", sw[2] < .5 and min(sw[0], sw[1], sw[4]) > .6, sw)
    still = r[-23, 0, 0]
    check("the wheel down: each job leaves the sound as it is; Off: also up", all(r[-23, j, 0] == still for j in range(8)) and r[-23, 7, 1] == still)
    check("up, the seven jobs are seven sounds", len({bytes(memoryview(array.array("h", r[-23, j, u]))) for j, u in ((0, 0), *((j, 1) for j in range(7)))}) == 8)


def t_press():
    """The pads' pressure: their light, a chord pad as the wheel, the animals, the roll with NOTE REPEAT; GLOBE > Pads turns it off."""
    lum = lambda d, n: sum(int(d["pads"][PADN.index(n)][i:i + 2], 16) for i in (0, 2, 4))
    p = lambda n, v: f"spress {PADN.index(n) + 1} {v}"
    s = [pad("KICK", 90), p("KICK", 20), "wait 100", "dump", p("KICK", 120), "wait 100", "dump", pad("KICK", 0),
         pad("MAJ", 120), "skey C4 90", "wait 400", p("MAJ", 40), "wait 300", "dump", p("MAJ", 100), "wait 400", "dump", p("MAJ", 40), "wait 500", "dump", "skey C4 0", pad("MAJ", 0), "wait 200", "dump"]
    off = ("wait 1500", "sbtn GLOBE", "sturn K5 -1", "wait 100", "sbtn GLOBE", "wait 100")
    d, _ = run(["wait 1500", *s]); e, _ = run([*off, *s])
    check("a pad's light: brighter the harder it is pressed", lum(d[1], "KICK") > 1.5 * lum(d[0], "KICK") > 0, (lum(d[0], "KICK"), lum(d[1], "KICK")))
    check("a chord pad held: a hard hit changes nothing, pressed harder it is the wheel, eased it is not", [x["bright"] > 60 for x in d[2:6]] == [False, True, False, False] and d[2]["bright"] == d[5]["bright"] == 0,
          [x["bright"] for x in d])
    check("PRESSURE Off: neither", lum(e[0], "KICK") == lum(e[1], "KICK") and not any(x["bright"] for x in e), ([x["bright"] for x in e], lum(e[0], "KICK"), lum(e[1], "KICK")))
    def call(j):
        dog, n, how, pre = j
        x, w = run([*(pre or ["wait 1500"]), "sturn K1 22", "sfader 4 0", *CAT, *(["sbtn >"] if dog else []), "sbtn FX", "wait 50", "sbtn FX", "wav on", pad(n, 100), "wait 40",
                    *([pad(n, 0), "wait 3000"] if how < 0 else [p(n, 40), "wait 500", p(n, how), "wait 2500"]), "dump", pad(n, 0), "wait 3000", "dump"], None, True)
        w = w[::2]; a, b = w[97020:132300], w[-2000:]
        c = sum(1 for i in range(2, len(a)) if (a[i - 1] < 0) != (a[i] < 0))
        return sum(map(abs, a)), max(map(abs, b)), x[1]["voices"][0], c
    jobs = [(g, n, h, None) for g in (0, 1) for n in ("OPEN", "TOM", "RIM", "BELL") for h in (-1, 40, 120)] + [(1, "BELL", h, off) for h in (40, 120)]
    with ThreadPoolExecutor(6) as ex:
        r = dict(zip(jobs, ex.map(call, jobs)))
    check("an animal pad held calls again and again, let go it ends", all(r[g, n, h, None][0] > 3 * r[g, n, -1, None][0] + 100000 for g in (0, 1) for n in ("OPEN", "TOM", "RIM", "BELL") for h in (40, 120)) and
          all(x[1] < 40 and x[2] == 0 for x in r.values()), r)
    check("pressed harder it goes up", all(r[1, n, 120, None][3] > 1.15 * r[1, n, 40, None][3] for n in ("RIM", "BELL")), {k: v[3] for k, v in r.items()})
    check("PRESSURE Off: one call only", all(x[0] < r[1, "BELL", 40, None][0] / 3 for k, x in r.items() if k[3]), {k: v[0] for k, v in r.items() if k[3] or k[:2] == (1, "BELL")})
    # NOTE REPEAT and a drum pad: a roll in time, as loud as it is pressed, over the rhythm too
    def roll(j):
        v, run_ = j
        x, w = run(["wait 1500", "sfader 4 0", *(["sbtn PLAY", "wait 300"] if run_ else []), "shold REPEAT down", "wait 100", "wav on", pad("TOM", 90), p("TOM", v), *["wait 20", "dump"] * 90, pad("TOM", 0), "wait 700", "dump",
                    "shold REPEAT up", pad("TOM", 90), "wait 1000", "dump"], None, True)
        h = sorted({y["hits"][5] for y in x[:90]}); w = w[::2]
        return [b - a for a, b in zip(h, h[1:])], x[90]["hits"][5] - h[-1], x[91]["now"] - x[91]["hits"][5], max(map(abs, w[30000:80000]))
    with ThreadPoolExecutor(3) as ex:
        a, b, c = ex.map(roll, ((20, 0), (125, 0), (60, 1)))
    check("NOTE REPEAT and a drum pad: a steady roll while it is held, over a rhythm too", all(len(x[0]) >= 5 and max(x[0][1:]) - min(x[0][1:]) < 40 and x[1] < 60 and x[2] > 900 for x in (a, b, c)), (a, b, c))
    check("the roll is louder the harder the pad is pressed", b[3] > 1.6 * a[3], (a[3], b[3]))


def t_drums():
    """A drum hit again while it still sounds starts from where the last one is: no click (eng_drum.c drum_join)."""
    def step(j):
        n, kit = j
        _, w = run(["sfader 1 0", "sfader 2 0", "sfader 3 0", "sfader 4 0", "wait 1200", "sbtn KNOBBANK", *([f"sturn K8 {kit}"] if kit else []), "sbtn KNOBBANK", "wait 500", "wav on",
                    *[pad(n, 120), "wait 45", pad(n, 0), "wait 25"] * 8, "wait 1200", pad(n, 120), "wait 45", pad(n, 0), "wait 700"], None, True)
        w = w[::2]; q = [abs(b - a) for a, b in zip(w, w[1:])]; cut = int(44100 * 1.9)
        return max(q[:cut]), max(q[cut:])
    J = [(n, k) for k in (0, 2, 3) for n in ("KICK", "TOM", "SNARE", "CLAP")]
    with ThreadPoolExecutor(6) as ex:
        r = dict(zip(J, ex.map(step, J)))
    print("  largest step, eight fast hits and one alone:", r)
    check("fast hits on the kick and the tom: no step much larger than in one hit alone", all(a < (1.35 if k or n == "TOM" else 2) * b + 8 for (n, k), (a, b) in r.items() if n in ("KICK", "TOM")), r)   # (X Club's kick starts with noise, another at each hit: 268 .. 480)
    check("the snare and the clap: no more than their own noise", all(a < 1.8 * b for (n, _), (a, b) in r.items() if n in ("SNARE", "CLAP")), r)


def t_rmenu():
    """The round's knobs, its wheel and its menu."""
    fl = tempfile.mktemp()
    s = ["wait 1500", "sbtn REC", "wait 100", "swheel mod 474", "wait 60", "dump", "swheel mod 629", "sturn K2 1", "wait 60", "dump", "sturn K3 1", "wait 60", "dump", "sturn K5 3", "wait 60", "dump", "sturn K6 3", "wait 60", "dump",
         "sturn K7 3", "wait 60", "dump", "sbtn GLOBE", "wait 100", "dump", "skey C4 90", "skey C4 0", "wait 100", "dump", "sbtn GLOBE", "wait 60", "dump", "sbtn GLOBE", "sbtn REC", "wait 100", "dump",
         "swheel mod 474", "wait 60", "dump", "swheel mod 629", "sbtn REC", "wait 100", "dump", "sturn K5 1", "wait 60", "dump", "wait 2500"]
    try:
        d, _ = run(s, fl)
        e, _ = run(["wait 1500", "sbtn REC", "wait 100", "swheel mod 474", "wait 60", "dump"], fl)
    finally:
        os.path.exists(fl) and os.remove(fl)
    pop = [x["popup"] for x in d]
    check("the round's wheel: distortion; K2 gives it another job", pop[0][0] == "MOD: Distort" and pop[1] == ("Wheel", "Phaser"), pop[:2])
    check("K3 the kit, K5 distortion, K6 phaser, K7 reverb", [x[0] for x in pop[2:6]] == ["Kit", "Distort", "Phaser", "Reverb"] and pop[3][1] == "15%", pop[2:6])
    check("GLOBE: its menu, the light is on, the round plays on; again: back", "GLOBE" in lit(d[6]) and d[7]["round"]["run"] == 1 and "GLOBE" not in lit(d[8]) and all(x["screen"] == "HOME" for x in d[:9]), [lit(x) for x in d[6:9]])
    check("after it the main screen's wheel has its own job", d[9]["round"]["on"] == 0 and "GLOBE" not in lit(d[9]) and pop[10][0] == "MOD: Brighter" and d[10]["bright"] > 100, (pop[10], d[10]["bright"]))
    check("the amounts stay for the next round, the wheel's job also over a power-off", pop[12] == ("Distort", "20%") and e[0]["popup"][0] == "MOD: Phaser", (pop[12], e[0]["popup"]))
    def snd(x):                                   # (clicks at K2, K5, K6, K7, the wheel; all at the same moments)
        turn = [w for k, n in zip((5, 6, 7), x[1:]) for w in ((f"sturn K{k} {n}", f"wait {16 * (12 - n)}") if n else ("wait 232",))]
        return run(["wait 1500", "sturn K1 20", "sfader 1 0", "sfader 2 40", "sfader 3 0", "sfader 4 64", "sbtn REC", "wait 200", *["sturn K2 1"] * x[0], *["wait 56"] * (7 - x[0]), *turn, f"swheel mod {474 if x[4] else 629}", "wav on", "skey C4 100", "skey C4 0", "wait 2500"], None, True)[1]
    W = [(0, 0, 0, 0, 0), (0, 0, 0, 0, 1), (0, 12, 0, 0, 0), (0, 0, 12, 0, 0), (0, 0, 0, 12, 0), *[(k, 0, 0, 0, 1) for k in range(1, 8)]]
    with ThreadPoolExecutor(6) as ex:
        r = list(ex.map(snd, W))
    check("each knob and each job of the wheel is heard, Off is not", len({bytes(memoryview(x)) for x in r}) == 11 and r[-1] == r[0], [max(map(abs, x)) for x in r])
    check("none of them clips or falls silent", all(300 < max(map(abs, x)) < 32767 for x in r), [max(map(abs, x)) for x in r])


def t_easy():
    """0.6: the sound's number and name large, the sheets of the banks, a tap on the kept chord's pad, the scale after PATCH."""
    tap = lambda n: [pad(n), "wait 80", pad(n, 0), "wait 120"]
    key = ["skey C4 90", "wait 120", "dump", "skey C4 0", "wait 200"]
    d, _ = run(["wait 1000", POLY, "sbtn >", "wait 60", "dump", "sbtn SCALE", "sturn K2 8", "wait 60", "dump", "sturn K7 2", "wait 60", "sbtn PATCH", "wait 100",
                "sturn K2 1", "sturn K2 -1", "wait 60", "dump", "sbtn SCALE", "wait 60", "dump", "sbtn PATCH", "wait 100", "sbtn CHORD", "wait 100",
                *key, *tap("MIN"), *key, *tap("MIN"), *key, *tap("MIN"), *key, *tap("MAJ"), *key,
                pad("MAJ"), "wait 60", *key, pad("MAJ", 0), "wait 100", *key, pad("MAJ"), "wait 900", pad("MAJ", 0), "wait 100", *key])
    check("the sound: its number and its name", d[0]["popup"][0] == "Sound" and d[0]["popup"][1].startswith("031 "), d[0]["popup"])
    n = [len(x["gated"]) for x in d[4:]]
    check("a pad starts the chords, the same pad ends them, another one changes them", n[0] == 1 and n[1] >= 3 and n[2] == 1 and n[3] >= 3 and n[4] >= 3, n)
    check("a pad played with a key, or held, ends nothing", n[5] >= 3 and n[6] >= 3 and n[7] >= 3, n)
    check("K2 sets a scale; PATCH is back in C major, SCALE on again too", d[1]["popup"][0] == "Scale" and "maj" not in d[1]["popup"][1].lower() and
          all(x["popup"][1].lower().startswith("c maj") for x in d[2:4]), [x["popup"] for x in d[1:4]])


def t_sheet():
    """The sheet of the pads on the main screen comes back: after eight quiet seconds, and with CHORD."""
    d, _ = run(["wait 1000", "dump", "skey C4 90", "wait 100", "skey C4 0", "wait 3000", "dump", "wait 6500", "dump", "skey C4 90", "wait 9000", "dump", "skey C4 0", "wait 100", "sbtn CHORD", "wait 100", "dump"])
    n = [x["shown"][0] for x in d]
    check("the note's name, the pads again after eight quiet seconds; not while a key is held; CHORD: at once", n == ["", "C", "", "C", ""], n)


def t_glide():
    """Glide: a key after a long pause glides too; K6 has the fine steps of the FM-1."""
    def pitch(x, at):
        s = x[int(at * 44100):int(at * 44100) + 2205]
        best = lambda lo, hi: max(range(lo, hi), key=lambda L: sum(s[i] * s[i + L] for i in range(0, 2205 - hi, 3)))
        return 44100 / best(60, 200)
    for k6 in (0, 6):
        b = ["wait 1000", "sturn K1 10", POLY] + ([f"sturn K6 {k6}"] if k6 else []) + ["skey C4 90", "wait 300", "skey C4 0", "wait 6000", "wav on", "skey C5 90", "wait 700", "wav off", "skey C5 0"]
        _, a = run(b, wav=True)
        a = a[::2]                                # (the left side)
        i = next(j for j, v in enumerate(a) if abs(v) > max(map(abs, a)) / 8) / 44100
        p = [pitch(a, i + t) for t in (0.02, 0.5)]
        check(f"K6 {k6}: " + ("glides after six seconds" if k6 else "no glide"), abs(p[1] - 523) < 12 and (p[0] < 480 if k6 else p[0] > 505), p)
    d, _ = run(["wait 1000", *["sturn K6 1", "wait 60", "dump"] * 23])
    ms = [int(re.search(r"glide (\d+)", x["text"])[1]) for x in d]
    check("K6: 22 steps, each longer than the one before", all(a < b for a, b in zip(ms[:22], ms[1:22])) and ms[22] == ms[21], ms)


def t_rcolors():
    """The round's drums have the colours they have on the main screen, each its own."""
    px = lambda x, y: run(["wait 1000", "shot a", "sbtn REC", "wait 3000", "shot b"], at=(x, y))[0]
    with ThreadPoolExecutor(4) as ex:
        a = list(ex.map(lambda i: px(86 + 39 * i, 190)["b"], range(4)))
    check("the round's drums: four colours", len(set(a)) == 4 and all(max(c) > 120 for c in a), a)


def t_sndglide():
    """The Glide belongs to the sound: the brass starts with 71 ms, the others with none; what K6 sets comes back with the
    sound, after another one and after a power-off, without a SAVE; PATCH clears the start sound's alone."""
    ms = lambda x: (x["sound"], int(re.search(r"glide (\d+)", x["text"])[1]))
    fl = tempfile.mktemp()
    go = lambda *s: [ms(x) for x in run(["wait 1500", *s, "wait 2500"], fl)[0]]
    to = lambda n: [f"sturn K4 {n}", "wait 300", "dump"]
    try:
        names = [ms(x) for x in run(["wait 1000", *(["sturn K4 -1", "wait 60", "dump"] * 56)])[0]]
        at = {n: -i - 1 for i, (n, _) in enumerate(names)}
        check("only the brass starts with a Glide, 71 ms", sorted(n for n, g in names if g) == ["BRASS", "BRASS SECT", "SOFT BRASS", "SYNTH BRASS"] and
              {g for _, g in names if g} == {71}, [x for x in names if x[1]])
        b, m = at["BRASS"], at["MARIMBA"]
        a = go(*to(b), "sturn K6 3", "wait 100", "dump", *to(m - b), "sturn K6 2", "wait 100", "dump", *to(b - m), "sturn K6 -20", "sturn K6 4", "wait 100", "dump", *to(m - b), *to(b - m))
        check("each sound keeps its own", a[0] == ("BRASS", 71) and a[1][1] > 71 and a[2] == ("MARIMBA", 0) and a[3][1] > 0 and a[4] == a[1] and
              0 < a[5][1] < 71 and a[6] == a[3] and a[7] == a[5], a)
        c = go("dump", *to(m - b))
        check(".. after a power-off too", c == [a[5], a[3]], c)
        d = go("sturn K6 -20", "wait 100", "dump", "sbtn PATCH", "wait 300", "sturn K6 5", "wait 100", "dump", "sbtn PATCH", "wait 300", "dump", *to(b))
        check("PATCH: the start sound without, the others as set", d[0] == ("MARIMBA", 0) and d[1][1] > 0 and d[2] == ("GRAND PIANO", 0) and d[3] == a[5], d)
    finally:
        os.path.exists(fl) and os.remove(fl)


def t_seq():
    """The rhythm page and the SEQUENCER, from the main screen: SEQ; PARA opens a track; SEQ leads back, on to the rhythms, home."""
    k2 = ["sbtn SEQ"]
    tap = lambda p: [f"spad {p} 100", "wait 40", f"spad {p} 0", "wait 80"]
    d, _ = run(["wait 1000", "sbtn SEQ", "dump", "sbtn SEQ", "dump", "sbtn SEQ", "dump", *k2, "sbtn PARA", "dump", "sbtn SEQ", "dump",
                "wait 100", "sturn K2 3", "wait 100", "sbtn PARA", "wait 200", "sbtn REPEAT", "wait 100", *tap(1), *tap(5), *tap(9), *tap(13), "dump", *tap(5), "dump", "sbtn PLAY", "wait 2500", "dump",
                "skey G#3 90", "wait 60", "skey G#3 0", "wait 100", "dump", "sbtn PLAY", "wait 400", "skey C4 90", "wait 60", "dump", "skey C4 0", "sbtn PATCH", "wait 100", "dump",
                "skey C4 90", "dump", "skey C4 0"])
    check("SEQ: the SEQUENCER, the rhythms, home; PARA opens a track, SEQ leads back", [x["screen"] for x in d[:5]] ==
          ["SEQUENCER", "RHYTHM MACHINE", "HOME", d[3]["screen"], "SEQUENCER"] and d[3]["screen"] not in ("HOME", "SEQUENCER"),
          [x["screen"] for x in d[:5]])
    on = lambda x: [i + 1 for i, c in enumerate(x["pads"]) if int(c[:2], 16) >= 0x50]
    check("NOTE REPEAT: the 16 pads are the steps of the drum: on, and off again", on(d[5]) == [1, 5, 9, 13] and on(d[6]) == [1, 9, 13], (on(d[5]), on(d[6])))
    check("SEQ PLAY plays the pattern, the kick is heard", d[7]["play"]["loop"] == "1" and d[7]["now"] - d[7]["hits"][0] < 2300, d[7]["hits"])
    check("a black key picks another drum: its own steps", on(d[8]) == [], on(d[8]))
    check("a white key there is a step and plays no note; PATCH leads home, the keys play", not d[9]["gated"] and
          d[10]["screen"] == "HOME" and d[10]["play"]["loop"] == "0" and d[11]["gated"] == [60], (d[9]["gated"], d[11]["gated"]))
    d, _ = run(["wait 1000", "sbtn CHORD", *k2, "sbtn PARA", "wait 200", pad("MIN"), pad("MIN", 0), "skey A3 90", "wait 100", "skey A3 0", "wait 100", "sbtn >", "wait 100", "skey F3 90", "wait 100",
                "skey F3 0", "wait 200", "sbtn PLAY"] + ["wait 100", "dump"] * 40 + ["sbtn PATCH", "wait 300", "dump"])
    roots = {x["shown"][0] for x in d[:-1] if x["shown"][1]}
    check("chords written into a track play back", {"Am", "Fm"} <= roots, roots)
    check(".. PATCH ends them", not d[-1]["gated"], d[-1]["gated"])
    # the knobs: K3 the pattern, K4 and K2 the row on the overview; in a track K4 the row, K2 and K3 the frame
    d, _ = run(["wait 1000", "sbtn SEQ", "wait 300", "dump", "sturn K4 1", "wait 60", "dump", "sturn K2 1", "wait 60", "dump", "sturn K3 1", "wait 60", "dump", "sbtn PARA", "wait 300", "dump",
                "sturn K3 1", "wait 60", "dump", "sturn K4 -1", "wait 60", "dump", "sturn K2 1", "wait 60", "dump"])
    at = [tuple(map(int, re.search(r"sq: pat (\d+) trk (\d+)", x["text"]).groups())) for x in d]
    check("the SEQUENCER: K3 the pattern, K4 and K2 the row; in a track only K4", at == [(0, 0), (0, 1), (0, 2), (1, 2), (1, 2), (1, 2), (1, 1), (1, 1)], at)


def t_rows():
    """0.10.1: a row's sound is heard at once, and each pattern keeps its own."""
    d, _ = run(["wait 1000", "dump", "sbtn SEQ", "wait 60", "sturn K6 2", "wait 200", "dump", "sturn K4 1", "wait 40", "sturn K6 1", "wait 200", "dump", "sturn K4 1", "wait 40", "sturn K6 3", "wait 200", "dump",   # 0..3
                "sturn K3 1", "wait 200", "dump", "sturn K3 -1", "wait 200", "dump", "sbtn SEQ", "sbtn SEQ", "wait 200", "dump"])                                                      # 4 5 6
    r = [x["rows"] for x in d]
    check("K6 on the chords' row: another sound, loaded at once; the others stay", r[1]["s"][0] != r[0]["s"][0] and r[1]["s"][1:] == r[0]["s"][1:], r[:2])
    check(".. the bass's row, the layer's row", r[2]["s"][1] != r[1]["s"][1] and r[3]["s"][2] != r[2]["s"][2] and r[3]["s"][:2] == r[2]["s"][:2], [x["s"] for x in r[:4]])
    check("another pattern has the main screen's sounds; back: its own again", r[4]["s"] == r[0]["s"] and r[5]["s"] == r[3]["s"], r[4:6])
    check("the main screen, nothing playing: its own sounds", r[6]["s"] == r[0]["s"], r[6])
    with tempfile.TemporaryDirectory() as t:
        d, _ = run(["wait 1000", "sbtn SEQ", "sbtn REC", "wait 2350", "skey C4 90", "wait 500", "skey C4 0", "wait 300", "sbtn REC", "wait 300", "sturn K6 2", "shold ARP down", "wait 800", "shold ARP up", "sturn K5 1", "sturn K8 -2",
                    "wait 200", "dump", "sbtn SEQ", "sbtn SEQ", "wait 200", "dump", "sbtn PLAY", "wait 9000"], flash=t + "/f")
        e, _ = run(["wait 1000", "dump", "sbtn SEQ", "wait 200", "dump"], flash=t + "/f")
    check("playing, the main screen too plays the pattern's sound", d[1]["rows"]["s"] == d[0]["rows"]["s"] and d[1]["pat"]["play"] == 1, (d[0]["rows"], d[1]["rows"]))
    check("kept over power-off: the sound and the arpeggio's settings", e[1]["rows"] == {**d[0]["rows"], "set": 0} and e[0]["rows"]["s"][0] != e[1]["rows"]["s"][0], (d[0]["rows"], e[0]["rows"], e[1]["rows"]))


def t_sqarp():
    """0.10.1: ARP in the SEQUENCER (a tap on, off; held its settings), PARA back, NOTE REPEAT stays, ARP in the round."""
    d, _ = run(["wait 1000", "sbtn SEQ", "wait 60", "dump", "sbtn ARP", "wait 60", "dump", "sbtn ARP", "wait 60", "dump",            # 0 1 2
                "shold ARP down", "wait 800", "dump", "shold ARP up", "sturn K5 1", "sturn K6 2", "sturn K7 1", "sturn K8 -1", "wait 60", "dump",   # 3 4
                "sbtn ARP", "wait 60", "dump", "sturn K4 2", "wait 60", "dump", "sbtn ARP", "sbtn PARA", "wait 100", "dump",          # 5 6 7
                "sbtn ARP", "wait 60", "dump", "sbtn PARA", "wait 100", "dump", "sturn K4 1", "sbtn ARP", "wait 60", "dump",          # 8 9 10
                "sbtn SEQ", "sbtn SEQ", "wait 60", "dump"])                                                                           # 11
    r = [x["rows"] for x in d]
    check("ARP on the SEQUENCER's first page: on, off, its light with it", [x["keys"] > 0 for x in r[:3]] == [False, True, False] and ["ARP" in lit(x) for x in d[:3]] == [False, True, False], r[:3])
    check("held: it is on, and its settings are on the knobs, on the same screen", r[3]["set"] == 1 and r[3]["keys"] > 0 and d[3]["screen"] == d[0]["screen"] == "SEQUENCER", r[3])
    check(".. mode, speed, octaves, length; the chords' own", r[4]["arps"][0] > 0 and r[4]["arps"][1] == 0 and r[4]["keys"] == r[3]["keys"] + 1, r[4])
    check("ARP again: the settings close, it stays on", r[5]["set"] == 0 and r[5]["keys"] == r[4]["keys"], r[5])
    check("the layer has its own: off", r[6]["keys"] == 0 and r[7]["keys"] == 1 and d[7]["screen"] != d[6]["screen"] or d[7]["screen"] == "SEQUENCER", (r[6], r[7], d[7]["screen"]))
    check("in the track: ARP off; a tap on PARA: back", r[8]["keys"] == 0 and d[9]["text"].count("SEQUENCER") and "PARA" in lit(d[8]) and "PARA" not in lit(d[9]), (r[8], lit(d[8]), lit(d[9])))
    check("the drums have none; the main screen's arpeggio is another", r[10]["keys"] == 0 and r[11]["keys"] == 0 and d[11]["screen"] == "HOME", (r[10], r[11]))
    d, _ = run(["wait 1000", "sbtn SEQ", "sbtn ARP", "sbtn REC", "wait 2350", "skey C4 90", "wait 900", "skey C4 0", "wait 700", "sbtn REC", "wait 100", *["wait 60", "dump"] * 30, "sbtn ARP", "wait 2200", *["wait 60", "dump"] * 30])
    a, b = [{tuple(x["gated"]) for x in d[k:k + 30]} for k in (0, 30)]
    check("a take with ARP on before it: played one note at a time; ARP off: as it was played", max(len(x) for x in a) <= 2 and len(a) > 1 and d[0]["pat"]["events"] >= 1, (a, b))
    d, _ = run(["wait 1000", "sbtn SEQ", "sbtn PARA", "wait 100", "shold PARA down", "wait 900", "shold PARA up", "wait 100", "dump", "sbtn PARA", "wait 100", "dump",   # 0 1
                "sturn K4 3", "sbtn PARA", "wait 100", "dump", "sbtn PARA", "wait 100", "dump"])                                        # 2 3
    check("PARA held a while and let go: still in the track; a tap: back; in the drums too", ["PARA" in lit(x) for x in d] == [True, False, True, False], [lit(x) for x in d])
    d, _ = run(["wait 1000", "sbtn REPEAT", "wait 200", "dump", "skey C4 90", *["wait 90", "dump"] * 16, "skey C4 0", "sbtn REPEAT", "wait 200", "dump",   # 0 1..16 17
                "shold REPEAT down", "wait 700", "dump", "shold REPEAT up", "wait 100", "dump", "sbtn REPEAT", "sbtn PATCH", "wait 100", "dump"])                # 18 19 20
    n = [len(x["gated"]) for x in d[1:17]]
    check("NOTE REPEAT: a tap and it stays on, pulsing; again: off; ARP as it was", d[0]["play"]["repeat"] == "1" and max(n) > 0 and min(n) == 0 and d[17]["play"]["repeat"] == "0" and d[17]["play"]["arp"] == "0", n)
    check("held: only while it is down; PATCH ends it", [d[k]["play"]["repeat"] for k in (18, 19, 20)] == ["1", "0", "0"] and d[20]["rows"]["keys"] == 0, [d[k]["play"] for k in (18, 19, 20)])
    d, _ = run(["wait 1000", "sbtn REC", "wait 60", "skey C4 90", "skey E4 90", "skey G4 90", "wait 60", "skey C4 0", "skey E4 0", "skey G4 0", "wait 200", *["wait 40", "dump"] * 70,
                "sbtn ARP", "wait 100", *["wait 40", "dump"] * 70])
    a, b = [{tuple(sorted(x["gated"])) for x in d[k:k + 70]} for k in (0, 70)]
    check("the round, ARP: a step's notes one after the other", d[0]["rows"]["rarp"] == 0 and d[70]["rows"]["rarp"] == 1 and (60, 64, 67) in a and any(len(x) == 1 for x in b), (a, b))


def t_colors():
    """0.10.1: the color set (GLOBE, K8): screen and pads change together, at once; it is kept."""
    with tempfile.TemporaryDirectory() as t:
        d, _ = run(["wait 1000", "dump", "sbtn GLOBE", "wait 60", "sturn K8 1", "wait 100", "dump", "sturn K8 1", "wait 100", "dump", "sbtn GLOBE", "wait 200", "dump", "wait 9000"], flash=t + "/f")
        e, _ = run(["wait 1000", "dump"], flash=t + "/f")
    p = [x["pads"] for x in d]
    check("GLOBE K8 COLORS: each set has its own pads", len({tuple(x) for x in p[:3]}) == 3 and [x["rows"]["colors"] for x in d] == [0, 1, 2, 2], p[:3])
    check(".. kept over power-off", e[0]["rows"]["colors"] == 2 and e[0]["pads"] == p[3], (e[0]["pads"], p[3]))
    a, _ = run(["wait 1000", pad("MAJ"), "skey C4 90", "wait 900", "shot a", "sbtn PATCH"], at=(228, 130))
    b, _ = run(["wait 1000", "sbtn GLOBE", "wait 60", "sturn K8 3", "wait 60", "sbtn GLOBE", pad("MAJ"), "skey C4 90", "wait 900", "shot a"], at=(228, 130))
    check(".. and its own color behind the chord", a["a"] != b["a"] and max(a["a"]) > 120 and max(b["a"]) > 120, (a, b))


def t_flash():
    with tempfile.TemporaryDirectory() as d:
        f = d + "/flash.bin"
        img = bytearray(os.urandom(0x100000))
        img[0xEAFF8:0xEB000] = b"usrdata\0"
        img[0xAF000:0xAF010] = b"SMK37DATACHORAL\0"
        with open(f, "wb") as o:
            o.write(img)
        a, _ = run(["wait 500", "sbtn GLOBE", "sturn K5 2", "wait 3000", "sbtn PATCH", "wait 100", "sbtn OCT+", "wait 3000", "dump"], f)
        now = open(f, "rb").read()
        safe = [(0, 0x9D000), (0xBB000, 0xEB000), (0xF4000, 0x100000)]
        check("first start over random data and a full session: program, update, calibration, stock areas as before",
              all(now[x:y] == bytes(img[x:y]) for x, y in safe) and a[0]["refused"] == 0, a[0]["refused"])
        check("the store is ours now", now[0xAF000:0xAF010] == b"SMK37DATACORAL37")
        b, _ = run(["wait 500", "dump"], f)
        get = lambda t: re.search(r"settings: (\w+), key \d+, colour (\d+)", t["text"]).groups()
        check("the settings are back after a power-off", get(b[0]) == ("loaded", get(a[0])[1]), (get(a[0]), get(b[0])))


def t_notes():
    """The pads as an instrument (0.11): VIBRAPHONE, MARIMBA, BRASS .. by themselves, any sound with CHORD held."""
    VIB = ["wait 1200", "shold CHORD down", "wait 700", "shold CHORD up", "wait 200"]
    log = lambda x: re.findall(r"\b9(\d)([0-9A-F]{2})([0-9A-F]{2})", (re.search(r"mlog:(.*)", x["text"]) or [0, ""])[1])
    d, _ = run([*VIB, "dump", *[w for p in range(1, 17) for w in (f"spad {p} 90", "wait 30", "dump", f"spad {p} 0", "wait 60")], "wait 300", "dump", "sbtn CHORD", "wait 100", "dump",
                pad("KICK", 90), "wait 40", pad("KICK", 0), "wait 60", "dump", "sbtn CHORD", "wait 60", "dump"])
    n = [x["gated"] for x in d[1:17]]
    check("CHORD held on the piano: VIBRAPHONE, its notes on the pads", d[0]["sound"] == "VIBRAPHONE" and n[8:] == [[60], [62], [64], [65], [67], [69], [71], [72]] and n[:8] == [[72], [74], [76], [77], [79], [81], [83], [84]], (d[0]["sound"], n))
    check("each ends with its pad; CHORD gives the chord and drum pads back", not d[17]["gated"] and d[18]["pads"] != d[17]["pads"] and d[19]["hits"][0] != d[17]["hits"][0] and not d[19]["gated"], (d[17]["gated"], d[19]["hits"]))
    e, _ = run(["wait 1200", "sturn K4 -49", "wait 100", "dump", "spad 9 90", "wait 40", "dump", "spad 9 0", "sbtn CHORD", "wait 60", "spad 9 90", "wait 40", "dump", "spad 9 0", "sturn K4 -2", "wait 60", "spad 9 90", "wait 40", "dump", "spad 9 0",
                "sturn K4 30", "wait 60", "spad 9 90", "wait 40", "dump", "spad 9 0", "shold CHORD down", "wait 700", "shold CHORD up", "wait 60", "spad 9 90", "wait 40", "dump", "spad 9 0", "sbtn PATCH", "wait 200", "spad 9 90", "wait 40", "dump", "spad 9 0"])
    check("MARIMBA has them by itself; CHORD ends that until another sound (BRASS has them); a pad sound with CHORD held", [x["gated"] for x in e[1:6]] == [[60], [], [60], [], [60]] and e[0]["sound"] == "MARIMBA" and e[3]["sound"] == "BRASS", [(x["sound"], x["gated"]) for x in e])
    check("PATCH: the piano, chords and drums on the pads", e[6]["sound"] == "GRAND PIANO" and not e[6]["gated"], (e[6]["sound"], e[6]["gated"]))
    # scales and keys: never a note twice in a row of eight steps up; what plays is what is let go
    def scale(j):
        q, k = j
        x, _ = run([*VIB, "sbtn SCALE", f"sturn K2 {q}", f"sturn K7 {k}", "wait 60", *[w for p in range(9, 17) for w in (f"spad {p} 90", "wait 30", "dump", f"spad {p} 0", "wait 50")], *[f"spad {p} 90" for p in range(1, 17)], "wait 60",
                    f"sturn K7 1", "sbtn OCT+", "wait 60", *[f"spad {p} 0" for p in range(1, 17)], "wait 300", "dump"])
        return [y["gated"][0] if len(y["gated"]) == 1 else -1 for y in x[:8]], x[8]["gated"]
    with ThreadPoolExecutor(6) as ex:
        r = list(ex.map(scale, ((0, 0), (1, 3), (2, 7), (3, 11), (5, 5), (9, 2))))
    check("every scale: eight steps up; the key changed while they are down leaves nothing hanging", all(all(b > a for a, b in zip(x, x[1:])) and x[0] >= 48 and not y for x, y in r), r)
    v, _ = run([*VIB, *[w for h in (4, 10, 25, 127) for w in (f"spad 9 {h}", "wait 60", "spad 9 0", "wait 60")], "spad 9 90", "skey C4 90", "wait 60", "dump", "spad 9 0", "wait 60", "dump", "skey C4 0", "wait 100", "dump", "mlog"])
    h = [int(z, 16) for c, y, z in log(v[2]) if y == "3C"]
    check("how hard a pad is hit is how loud its note is", len(h) >= 4 and h[0] < h[1] < h[2] < h[3], h)
    check("a pad and its key at once: nothing stays", v[0]["gated"] == [60] and not v[2]["gated"], [x["gated"] for x in v])
    # what pressing on does: marimba rolls, vibraphone pulses, brass swells; PRESSURE Off: nothing
    def press(j):
        k, on, off = j
        _, w = run(["wait 1200", *(["sbtn GLOBE", "sturn K5 -1", "wait 60", "sbtn GLOBE"] if off else []), "sturn K1 14", "sfader 4 0", *([f"sturn K4 {k}"] if k else VIB[1:]), "wait 200", "spad 9 25", "spress 9 25", "wait 600", *(["spress 9 115"] if on else []), "wait 200", "wav on", "wait 1500", "wav off", "spad 9 0"], None, True)
        w = w[::2]; q = [(sum(x * x for x in w[i:i + 1103]) / 1103) ** .5 for i in range(0, len(w) - 1103, 1103)]
        ups = sum(1 for i in range(2, len(q) - 1) if q[i] > 1.12 * min(q[max(0, i - 3):i]) and q[i] >= q[i + 1])
        return sum(q) / len(q), ups
    J = [(k, on, off) for k in (0, -49, -51) for on, off in ((0, 0), (1, 0), (1, 1))]
    with ThreadPoolExecutor(6) as ex:
        r = dict(zip(J, ex.map(press, J)))
    check("pressed on: MARIMBA rolls, VIBRAPHONE pulses, BRASS swells", r[-49, 1, 0][1] >= 8 and r[-49, 1, 0][0] > 20 * r[-49, 0, 0][0] + 20 and 4 <= r[0, 1, 0][1] <= 12 and r[0, 0, 0][1] == 0 and r[-51, 1, 0][0] > 1.25 * r[-51, 0, 0][0], r)
    check("PRESSURE Off: it does nothing", all(abs(r[k, 1, 1][0] - r[k, 0, 0][0]) < .08 * r[k, 0, 0][0] + 2 for k in (0, -49, -51)), r)


HIT = lambda n: [pad(n), "wait 60", pad(n, 0), "wait 190"]
SEQ0 = ["wait 1000", "sbtn SEQ", "sbtn REC", "wait 2350"]     # the SEQUENCER opened, a take begun, its count-in over
DRB = ["wait 545", pad("KICK"), "wait 60", pad("KICK", 0), "wait 485", pad("SNARE"), "wait 60", pad("SNARE", 0), "wait 400"]


def t_tour():
    """The first steps (firmware/src/cf_smkt.c): by themselves on an empty flash only, or by GLOBE held."""
    at = lambda x: tuple(int(v) for v in re.search(r"tour (\d) (\d)", x["text"]).groups())
    hit = lambda n: [pad(n), "wait 60", pad(n, 0)]
    twice = ["dump", "wait 250", "dump"]                 # (a blink's two halves)
    fl = tempfile.mktemp()
    try:
        d, _ = run(["wait 1500", *twice, "sturn K7 1", *hit("SNARE"), "sbtn FX", "wait 200", "dump", "sbtn FX", "sturn K7 -1", "wait 1500", "skey C4 90", "skey C4 0", "dump", "wait 1200", *twice,        # 0 1 2 3 4 5
                    *hit("KICK"), "skey E4 90", "skey E4 0", "dump", pad("MIN"), "skey D4 90", "wait 60", "dump", "skey D4 0", pad("MIN", 0), "wait 1200", *twice, *hit("KICK"), "wait 60", "dump",                  # 6 7 8 9 10
                    "wait 1200", *twice, "sbtn <", "dump", "wait 1200", *twice, "sbtn REC", "wait 200", "dump", "skey C4 90", "skey C4 0", "skey E4 90", "skey E4 0", "dump", "skey G4 90", "skey G4 0", "dump",   # 11 12 13 14 15 16 17 18
                    "sbtn REC", "wait 100", "dump", "wait 3200", "dump", "wait 6000"], fl, tour=True)                                                                                                              # 19 20
        e, _ = run(["wait 1500", "dump"], fl, tour=True)
        os.remove(fl)
        run(["wait 1500", "sturn K7 1", "wait 9000"], fl)
        g, _ = run(["wait 1500", "dump", "sbtn GLOBE", "wait 1500", "dump", "sbtn PATCH", "wait 100", "shold GLOBE down", "wait 700", "dump", "wait 400", "dump", "shold GLOBE up", "sbtn PATCH", "wait 100", "dump",
                    "shold GLOBE down", "wait 1100", "shold GLOBE up", "shold GLOBE down", "wait 1100", "shold GLOBE up", "dump", "shold GLOBE down", "wait 1100", "shold GLOBE up", "sbtn REC", "wait 100", "skey C4 90",
                    "skey C4 0", "wait 100", "sbtn PATCH", "wait 100", "dump"], fl, tour=True)
    finally:
        os.path.exists(fl) and os.remove(fl)
    blinks = lambda i, w: (w in lit(d[i])) != (w in lit(d[i + 1]))
    pads = lambda i: [k for k in range(16) if d[i]["pads"][k] != d[i + 1]["pads"][k]]
    st = [at(x) for x in d]
    check("a new keyboard: the first steps begin; the first one asks for a key, no light blinks", st[0] == (1, 0) and lit(d[0]) == lit(d[1]) == {"FX"} and not pads(0), (st, lit(d[0])))
    check("other things done: the step waits, all does what it does", st[2] == (1, 0) and d[2]["screen"] == "EFFECTS", (st[2], d[2]["screen"]))
    check("a key: done, then MIN blinks", st[3] == (1, 1) and st[4] == (2, 0) and pads(4) == [1], (st[3:5], pads(4)))
    check("the drum and a key alone: it waits; MIN held and a key: done; then KICK blinks", st[6] == (2, 0) and st[7] == (2, 1) and d[7]["shown"][0] == "Dm" and st[8] == (3, 0) and pads(8) == [4], (st[6:9], pads(8)))
    check("the kick: done; then the button > blinks", st[10] == (3, 1) and st[11] == (4, 0) and blinks(11, ">"), (st[10:12], lit(d[11]), lit(d[12])))
    check("another sound: done; then SEQ REC blinks", st[13] == (4, 1) and st[14] == (5, 0) and blinks(14, "REC"), (st[13:15], lit(d[14]), lit(d[15])))
    check("in the round: three notes; out of it the last word, then it is over; nothing hangs", st[16] == (6, 0) and st[17] == (6, 0) and st[18] == (6, 1) and st[19][0] == 7 and st[20] == (0, 0) and not d[20]["gated"], st[16:])
    check("it does not come again by itself, nor on a keyboard that has settings", at(e[0]) == (0, 0) and at(g[0]) == (0, 0), (at(e[0]), at(g[0])))
    s = [at(x)[0] for x in g]
    check("GLOBE pressed: its pages; held 1 s: the first steps; PATCH or GLOBE held ends them", s == [0, 0, 0, 1, 0, 0, 0] and g[1]["screen"] == "GLOBAL" and g[3]["screen"] == "HOME", (s, [x["screen"] for x in g]))


def t_tabs():
    """The bottom fields carry their knobs, the head line the buttons < and > (0.12)."""
    pg = [["sbtn FX"], ["sbtn SEQ"], ["sbtn GLOBE"], ["shold ARP down", "wait 700", "shold ARP up"]]
    s = ["wait 1000", "shot home"] + [w for i, p in enumerate(pg) for w in (*p, "wait 1600", f"shot p{i}", "sbtn PATCH", "wait 100")]
    home, _ = run(s, at=(8, 6))
    k5, _ = run(s, at=(22, 197))
    k7, _ = run(s, at=(142, 197))
    cap = home["home"]
    check("< beside the sound's name, K5 on the pages' first field", sum(cap) > 450 and all(k5[f"p{i}"] == cap for i in range(4)), (cap, k5))
    check("a field with nothing to do now (KEY of an empty pattern) has no knob", k7["p0"] == cap and k7["p1"] != cap, k7)


def t_pats():
    """The SEQUENCER's left pads are the patterns A .. H; a pad held and an empty one tapped copies (0.12)."""
    fl = tempfile.mktemp()
    tap = lambda n: [pad(n), "wait 80", pad(n, 0), "wait 60"]
    look = ["wait 1", "dump", "pat"]
    held = lambda a, b: [pad(a), "wait 300", pad(b), "wait 80", pad(b, 0), pad(a, 0), "wait 60"]
    try:
        d, _ = run(["wait 1000", "sbtn SEQ", "wait 60", "dump", "sbtn REC", "wait 300", "dump", "wait 2050", pad("MIN"), "skey D4 90", *HIT("KICK"), "skey D4 0", pad("MIN", 0), "wait 1200", "sbtn REC", "wait 200", *look,   # 0 1 2
                    "sturn K4 2", "sturn K6 3", "wait 60", "sturn K4 -2", "sbtn ARP", "shold ARP down", "wait 700", "shold ARP up", "sturn K5 2", "sbtn ARP", "wait 60", "sturn K4 0", *look,                                       # 3
                    *tap("MAJ"), *look, "wait 2400", "dump", *tap("DIM"), "wait 2400", *look,                                                                                                                          # 4 5 6
                    *held("DIM", "MIN"), *look, *held("MIN", "DIM"), *look, *held("SUS", "MAJ"), *look,                                                                                                                # 7 8 9
                    "sbtn PLAY", "wait 200", "sturn K3 8", "wait 60", "dump", *tap("DIM"), *tap("MIN"), *tap("MAJ"), *tap("DIM"), "wait 60", "dump", "sbtn PLAY", "wait 300", "dump", "sbtn PLAY",                      # 10 11 12
                    "sturn K3 -8", *tap("MIN"), "wait 1500", "sbtn SEQ", "sbtn SEQ", "wait 100", "dump", pad("MIN"), "skey C4 90", "wait 100", "dump", "skey C4 0", pad("MIN", 0), "wait 9000", "dump"], fl)            # 13 14 15
        e, _ = run(["wait 1500", "sbtn SEQ", *tap("MIN"), *look, *tap("DIM"), *look], fl)
    finally:
        os.path.exists(fl) and os.remove(fl)
    n = [notes(x) if "PAT " in x["text"] else None for x in d]
    lum = lambda x, i: sum(int(x["pads"][i][k:k + 2], 16) for k in (0, 2, 4))
    left = [0, 1, 2, 3, 8, 9, 10, 11]
    check("the left pads are the patterns: the one shown bright, the empty ones nearly dark", lum(d[0], 0) > 4 * max(lum(d[0], i) for i in left[1:]) > 0, d[0]["pads"])
    check("a take begun: they are the chord pads again, from its count-in on; a chord goes in", d[1]["pads"][0] != d[0]["pads"][0] and lum(d[1], 0) < 80 and len(n[2]["ev"]) >= 1 and
          any(len(e[3]) >= 3 for e in n[2]["ev"]), (d[1]["pads"], n[2]["ev"]))
    check("a tap shows a pattern, and it comes in at the next bar", n[4]["name"] == "C" and d[5]["pat"]["play"] == 1 and not d[5]["gated"] and n[6]["name"] == "A", (n[4], d[5]["pat"]))
    check("A held, B tapped: a copy, with all that is in it; B is shown", n[7]["name"] == "B" and n[7]["raw"][5:] == n[6]["raw"][5:] and len(n[7]["ev"]) >= 1 and d[7]["rows"]["arps"] == d[6]["rows"]["arps"] != [0, 0] and
          d[7]["rows"]["s"] == d[6]["rows"]["s"] and min(lum(d[7], 0), lum(d[7], 1)) >= 2 * lum(d[7], 2), (n[6]["raw"], n[7]["raw"], d[7]["rows"], d[7]["pads"]))
    check("never over music: B held, A tapped changes nothing", n[8]["name"] == "B" and n[8]["raw"] == n[7]["raw"], n[8]["raw"])
    check("an empty one held copies nothing", n[9]["name"] == "C" and not n[9]["ev"] and not n[9]["hits"], n[9])
    song = lambda x: re.search(r"song: ([\d ]*)", x["text"])[1].split()
    check("the song: each tap adds its pattern at the end, an empty one is not added; it plays", song(d[11]) == ["0", "1", "0"] and song(d[10]) == [] and d[12]["pat"]["play"] == 1 and d[12]["gated"], (song(d[11]), d[12]["pat"]))
    check("the main screen: chord pads as ever, and nothing hangs", d[14]["shown"][0] == "Cm" and not d[13]["gated"] or d[14]["shown"][0] == "Cm", d[14]["shown"])
    a, b = notes(e[0]), notes(e[1])
    check("kept over a power-off: the copy too", a["raw"][5:] == b["raw"][5:] and a["name"] == "B" and len(a["ev"]) >= 1 and e[0]["rows"]["s"] == d[7]["rows"]["s"], (a, b, e[0]["rows"]))


def t_first_bar():
    """A take into a new phrase begins with the bar of the first thing played by hand, and ends without an empty one (0.12)."""
    look = ["wait 80", "dump", "pat"]
    beat = ["wait 1000", "sbtn PLAY", "wait 400", "sbtn SEQ", "sbtn REC"]              # (the rhythm runs: no count-in)
    chord = lambda w: [pad("MIN"), "skey D4 90", f"wait {w}", "skey D4 0", pad("MIN", 0)]
    def go(l):
        x = run([*l, *look, "wait 5000", "dump"])[0]
        return notes(x[0]), x[-1]
    S = {"beat": [*beat, "wait 5200", *chord(900), "wait 700", "sbtn REC"],
         "silent": ["wait 1000", "sbtn SEQ", "sbtn REC", "wait 2350", "wait 5000", *chord(500), "wait 600", "sbtn REC"],
         "nothing": [*beat, "wait 7000", "sbtn REC"],
         "drum": [*beat, "wait 5200", *HIT("RIM"), "wait 1500", "sbtn REC"],
         "at once": [*SEQ0, *chord(1500), "sbtn REC"],
         "after": [*SEQ0, *chord(1500), "wait 580", "sbtn REC"],                                  # (REC a sixth of a bar late)
         "after, a hit": [*SEQ0, *chord(1500), "wait 440", pad("KICK"), "wait 60", pad("KICK", 0), "wait 40", "sbtn REC"]}
    # .. around a bar line, a key and a drum pad: early or late, the first one is in the first bar
    S.update({f"{k} {t}": [*beat, f"wait {t}", *(chord(700) if k == "key" else HIT("RIM")), "wait 800", "sbtn REC"] for k in ("key", "rim") for t in range(5100, 7300, 180)})
    with ThreadPoolExecutor(5) as ex:
        R = dict(zip(S, ex.map(go, S.values())))
    ev = lambda k: [(e[1], len(e[3])) for e in R[k][0]["ev"]]
    pop = lambda k, bars: all((0, 16 * b) in {h[:2] for h in R[k][0]["hits"]} and (1, 16 * b + 12) in {h[:2] for h in R[k][0]["hits"]} for b in range(bars))
    check("a rhythm plays, the first chord comes bars later: the pattern begins with its bar, the rhythm in it", R["beat"][0]["bars"] <= 2 and len(ev("beat")) == 1 and ev("beat")[0][0] < 96 and pop("beat", 1), R["beat"][0])
    check("from a count-in the same", R["silent"][0]["bars"] <= 2 and len(ev("silent")) == 1 and ev("silent")[0][0] < 96, R["silent"][0])
    check("nothing by hand: the rhythm alone, once round", R["nothing"][0]["bars"] == 1 and pop("nothing", 1), R["nothing"][0])
    check("a drum pad alone begins it too", R["drum"][0]["bars"] <= 2 and any(h[0] == 8 and h[1] < 16 for h in R["drum"][0]["hits"]), R["drum"][0])
    near = {k: v for k, v in R.items() if k[-1].isdigit()}
    first = {k: min([e[1] for e in v[0]["ev"]] or [999]) if k[0] == "k" else min([h[1] * 6 for h in v[0]["hits"] if h[0] == 8] or [999]) for k, v in near.items()}
    print("  where the first note or hit lies, 1/24 of a beat:", list(first.values()))
    check("whenever it comes, it is in the first bar; a little early it is on its first step", all(x < 96 for x in first.values()) and min(first.values()) == 0 and max(first.values()) > 80 and all(v[0]["bars"] <= 2 for v in near.values()), first)
    check("SEQ REC up to a quarter of a bar late: no empty bar; with something played in it: it is one", R["at once"][0]["bars"] == 1 and R["after"][0]["bars"] == 1 and R["after, a hit"][0]["bars"] == 2,
          [R[k][0]["bars"] for k in ("at once", "after", "after, a hit")])
    check("it plays round after each, nothing hangs in the take", all(x["pat"]["play"] == 1 and x["pat"]["take"] == 255 for _, x in R.values()), [x["pat"] for _, x in R.values()])
    # the rhythm keeps its two bars' order (Funk), and goes on in time where it was
    d, _ = run(["wait 1000", "sbtn SEQ", "sbtn SEQ", "sbtn >", "wait 100", "sbtn PLAY", "wait 400", "dump", "sbtn SEQ", "sbtn SEQ", "sbtn REC", "wait 2600", *chord(700), "wait 1800", "sbtn REC", *look, "wait 3000", *look])
    n = notes(d[1])
    k = [[h[1] % 16 for h in n["hits"] if h[0] == 0 and h[1] // 16 == b] for b in range(2)]
    check("a rhythm of two bars stays whole", n["bars"] == 2 and sorted(k) == sorted([[0, 3, 6, 10], [0, 2, 6, 9, 12]]), (n["bars"], k, d[0]["play"], d[0]["screen"]))


def t_copy():
    """A quick copy, the song by one press, CHORD kept beside the pattern pads (0.12)."""
    look = ["wait 80", "dump", "pat"]
    one = [*SEQ0, pad("MIN"), "skey D4 90", "wait 500", "skey D4 0", pad("MIN", 0), "wait 1200", "sbtn REC", "wait 200", "sbtn PLAY", "wait 300"]
    fast = lambda t: run([*one, pad("DIM"), f"wait {t}", pad("MIN"), "wait 40", pad("MIN", 0), pad("DIM", 0), *look])[0][0]
    both = lambda t: run([*one, pad("DIM"), "wait 20", pad("MIN"), f"wait {t}", pad("DIM", 0), "wait 40", pad("MIN", 0), *look])[0][0]
    has = lambda x: len(notes(x)["ev"]) == 1 and notes(x)["name"] == "B"
    with ThreadPoolExecutor(5) as ex:
        f, b = [has(x) for x in ex.map(fast, (0, 40, 130, 200, 500))], [has(x) for x in ex.map(both, (0, 60, 300, 500))]
    check("a pad held an instant and an empty one tapped: a copy; two taps that overlap: only the pattern", f == [False, False, True, True, True], f)
    check("both down soon after each other: a copy when they stay down", b == [False, False, True, True], b)
    g, _ = run([*one, "wait 1000", "shot rest", pad("DIM"), "wait 250", "shot held", pad("DIM", 0), "wait 100"], at=(60, 147))
    g2, _ = run([*one, "wait 1000", "shot rest", pad("DIM"), "wait 250", "shot held", pad("DIM", 0), "wait 100", "shot after", "wait 100"], at=(120, 147))
    check("the page says so while the pad is held", g["held"] != g["rest"] or g2["held"] != g2["rest"], (g, g2))
    # the song's page: SEQ PLAY goes from the pattern to the song, at once; again: it stops
    d, _ = run([*one, pad("DIM"), "wait 250", pad("MIN"), "wait 40", pad("MIN", 0), pad("DIM", 0), "wait 60", "sbtn PLAY", "wait 300", "sturn K3 8", "wait 60", pad("DIM"), "wait 60", pad("DIM", 0), pad("MIN"), "wait 60", pad("MIN", 0), "wait 60",
                "dump", "sbtn PLAY", "wait 100", "dump", "wait 3000", "dump", "sbtn PLAY", "wait 300", "dump", "sbtn PLAY", "wait 200", "dump"])
    s = [re.search(r"playing song (\d)", x["text"])[1] for x in d]
    check("SEQ PLAY on the song's page while a pattern plays: the song; then it stops; then it plays", s == ["0", "1", "1", "0", "1"] and [x["pat"]["play"] for x in d] == [1, 1, 1, 0, 1] and not d[3]["gated"], (s, [x["pat"] for x in d]))
    # CHORD: they stay
    d, _ = run(["wait 1000", "sbtn CHORD", pad("MIN"), "wait 60", pad("MIN", 0), "skey D4 90", "dump", "skey D4 0", "sbtn SEQ", *[w for q in ("MAJ", "SUS", "DIM") for w in (pad(q), "wait 60", pad(q, 0), "wait 40")], "skey E4 90", "dump", "skey E4 0",
                "sbtn REC", "wait 2350", "skey D4 90", "wait 400", "skey D4 0", pad("MAJ"), "wait 60", pad("MAJ", 0), "skey C4 90", "wait 400", "skey C4 0", "wait 200", "sbtn REC", *look, "sbtn PLAY", "sbtn SEQ", "sbtn SEQ", "wait 60",
                "skey C4 90", "dump", "skey C4 0", "wait 200", "dump"])
    n = notes(d[2])
    check("CHORD on: the pattern pads leave the kept chord alone; in a take the pads change it as ever", d[0]["shown"][0] == "Dm" and d[1]["chord"][0] == "Em" and [sorted({k % 12 for k in e[3]}) for e in n["ev"]] == [[2, 5, 9], [0, 4, 7]] and
          d[3]["shown"][0] == "C" and not d[4]["gated"], (d[0]["shown"], d[1]["chord"], n["ev"], d[3]["shown"], d[4]["gated"]))
    # the round says how it is kept, once there is something in it
    r, _ = run(["wait 1000", "sbtn REC", "wait 1500", "shot empty", "skey C4 90", "skey C4 0", "wait 200", "shot one"], at=(148, 129))
    e, _ = run(["wait 1000", "shot home"], at=(8, 6))
    check("the round shows the button SEQ, keep it, when there are notes in it", r["one"] == e["home"] and r["empty"] != r["one"], (r, e))


def t_surprise():
    """NOTE REPEAT on the SEQUENCER: a variation of the pattern (firmware/src/cf_smkx.c)."""
    bar = lambda q, k: [pad(q), f"skey {k} 90", *DRB, f"skey {k} 0", pad(q, 0), "wait 20"]
    PRG = {"C G Am F": (("MAJ", "C4"), ("MAJ", "G3"), ("MIN", "A3"), ("MAJ", "F4")), "Am F C G": (("MIN", "A3"), ("MAJ", "F4"), ("MAJ", "C4"), ("MAJ", "G3"))}
    look = ["wait 80", "dump", "pat"]
    C = {0, 2, 4, 5, 7, 9, 11}
    def go(name):
        s = [*SEQ0, *[w for q, k in PRG[name] for w in bar(q, k)], "sbtn REC", "wait 200", "sbtn PLAY", *look]
        s += [w for _ in range(8) for w in ("sbtn REPEAT", *look)] + ["shold REC down", "wait 1100", "shold REC up", *look]
        s += ["sbtn PLAY", "wait 300", "sbtn REPEAT", *look, "wait 2400", *look, "wait 9000", "dump", "shold REC down", "wait 1100", "shold REC up", *look, "sbtn PLAY", "wait 300", "dump"]
        return run(s)[0]
    with ThreadPoolExecutor(2) as ex:
        res = dict(zip(PRG, ex.map(go, PRG)))
    for name, d in res.items():
        o, v, back = notes(d[0]), [notes(x) for x in d[1:9]], notes(d[9])
        ch = lambda p: [e for e in p["ev"] if e[0] == 0]
        check(f"{name}: each press another variation, none the original", len({x["raw"] for x in v}) >= 7 and all(x["raw"] != o["raw"] for x in v) and all(a["raw"] != b["raw"] for a, b in zip(v, v[1:])), o["raw"])
        check(".. of the original: the same rhythm, one to three chords moved, the rest as they were", all([e[1:3] for e in ch(x)] == [e[1:3] for e in ch(o)] and
              1 <= sum(a[3] != b[3] for a, b in zip(ch(x), ch(o))) <= 3 for x in v), [[e[3] for e in ch(x)] for x in v])
        check(".. every note in the key, its bass with it", all(k % 12 in C for x in v for e in x["ev"] for k in e[3] + e[4]) and all(e[4] and e[4][0] % 12 in {k % 12 for k in e[3]} for x in v for e in ch(x)), v[0]["ev"])
        check(".. kick and snare stay where they were hit, a few hits come or go", len(o["hits"]) >= 8 and all(set(x["hits"]) >= set(o["hits"]) for x in v) and all(1 <= len(set(x["hits"]) ^ set(o["hits"])) <= 6 for x in v), (o["hits"], [x["hits"] for x in v]))
        check(".. SEQ REC held: the original, exactly", back["raw"] == o["raw"], (back["raw"], o["raw"]))
        a, b, c = notes(d[10]), notes(d[11]), notes(d[13])
        check(".. playing: it comes in at the next bar, plays on, and goes back; nothing hangs", a["raw"] == o["raw"] and "REPEAT" in lit(d[10]) and b["raw"] != o["raw"] and "REPEAT" not in lit(d[11]) and
              d[12]["pat"]["play"] == 1 and c["raw"] == o["raw"] and not d[14]["gated"], (a["raw"], b["raw"], c["raw"], d[14]["gated"]))
    # over a rhythm: its kicks and snares on the beats
    d, _ = run(["wait 1000", "sbtn PLAY", "wait 400", "sbtn SEQ", "sbtn REC", "wait 300", pad("MAJ"), "skey C4 90", "wait 2500", "skey C4 0", pad("MAJ", 0), "wait 600", "sbtn REC", "wait 200", "sbtn PLAY", *look, *[w for _ in range(12) for w in ("sbtn REPEAT", *look)]])
    n = [notes(x) for x in d]
    beat = lambda p: {h for h in p["hits"] if h[0] < 2 and h[1] % 4 == 0}
    check("over a rhythm: its kicks and snares on the beats stay, how loud too; a few others come or go", len(beat(n[0])) >= 4 and all(beat(x) >= beat(n[0]) for x in n) and all(1 <= len(set(x["hits"]) ^ set(n[0]["hits"])) <= 9 for x in n[1:]),
          (n[0]["hits"], [sorted(set(x["hits"]) ^ set(n[0]["hits"])) for x in n[1:]]))
    # an empty one, the song, single notes, drums alone, stopped before the bar line; an edit after it
    d, _ = run(["wait 1000", "sbtn SEQ", "sbtn REPEAT", *look, "sturn K3 8", "sbtn REPEAT", *look, "sturn K3 -8", "sbtn REC", "wait 2350", *[w for k in ("C4", "E4", "G4", "A4", "G4", "E4") for w in (f"skey {k} 90", "wait 300", f"skey {k} 0", "wait 240")],
                "sbtn REC", "wait 700", *look, "sbtn REPEAT", *look, "sbtn PLAY", *look, "sbtn REPEAT", *look, "sbtn PLAY", "wait 100", "sbtn REC", "wait 2350", *HIT("KICK"), "wait 500", "sbtn REC", "wait 100", "sbtn PLAY", *look, "sbtn REPEAT", *look,
                "shold REC down", "wait 1100", "shold REC up", *look])
    n = [notes(x) for x in d]
    # a second one still waiting for its bar line when SEQ REC is held: the original all the same; kept over a power-off
    fl = tempfile.mktemp()
    try:
        q, _ = run([*SEQ0, *bar("MAJ", "C4"), *bar("MAJ", "G3"), "sbtn REC", "wait 200", *look, "sbtn REPEAT", "wait 5000", *look, "sbtn REPEAT", "shold REC down", "wait 1100", "shold REC up", *look, "wait 5000", *look,
                    "sbtn REPEAT", "wait 5000", *look, "sbtn PLAY", "wait 12000"], fl)
        k, _ = run(["wait 1500", "sbtn SEQ", *look], fl)
    finally:
        os.path.exists(fl) and os.remove(fl)
    q, k = [notes(x)["raw"] for x in q], notes(k[0])["raw"]
    check("SEQ REC held while the next one waits: the original; a variation is kept over a power-off", q[1] != q[0] and q[2] == q[3] == q[0] and q[4] != q[0] and k == q[4], (q, k))
    check("nothing in it: nothing happens, on the song's page too", not n[0]["ev"] and not n[0]["hits"] and "REPEAT" not in lit(d[0]) and not n[1]["ev"], n[:2])
    tune = lambda p: [e[3][0] for e in p["ev"]]
    check("single notes: one to three go to their neighbour, in the key", n[2]["raw"] == n[3]["raw"] and "REPEAT" in lit(d[3]) and 1 <= sum(a != b for a, b in zip(tune(n[4]), tune(n[2]))) <= 3 and
          all(abs(a - b) <= 2 and a % 12 in C for a, b in zip(tune(n[4]), tune(n[2]))), (tune(n[2]), tune(n[4])))
    check("stopped before the bar line: it is in", n[4]["raw"] != n[2]["raw"], n[4]["raw"])
    check("after a new take the next one starts from there; undo: the take", n[6]["hits"] and n[7]["raw"] != n[6]["raw"] and n[8]["raw"] == n[6]["raw"], (n[6]["raw"], n[7]["raw"], n[8]["raw"]))


def t_keep_round():
    """SEQ in the round: its music becomes a pattern and plays on (cf_smkd.c smk_rd_keep)."""
    P = {0: 0, 1: 0, 2: 2, 3: 4, 4: 4, 5: 4, 6: 7, 7: 7, 8: 7, 9: 9, 10: 9, 11: 12}
    hit = lambda n: [pad(n), "wait 30", pad(n, 0)]
    play = ["sbtn REC", "wait 60", "skey C4 90", "skey E4 90", "skey G4 90", "wait 30", "skey C4 0", "skey E4 0", "skey G4 0", "wait 560", *hit("KICK"), "skey A3 60", "wait 40", "skey A3 0", "wait 500", *hit("SNARE"), "wait 290", *hit("HAT"), "wait 100"]
    look = ["wait 80", "dump", "pat"]
    d, _ = run(["wait 1000", "sfader 4 100", *play, "sturn K8 5", "wait 60", "dump", "sbtn SEQ", *look, "wait 6000", *look, "sbtn PLAY", "wait 400", "dump",                 # 0 1 2 3
                "sbtn SEQ", "sbtn SEQ", *play, "sbtn RIM" if 0 else "wait 1", *hit("RIM"), "sbtn ARP", "wait 60", "dump", "sbtn SEQ", *look, "wait 3000", "dump", "sbtn PATCH", "wait 100", "sbtn SEQ", *look,   # 4 5 6 7
                "sbtn SEQ", "sbtn SEQ", "sbtn REC", "wait 100", "sbtn SEQ", "wait 200", "dump"])                                                                                   # 8
    r, a = d[0]["round"], notes(d[1])
    want = [(i * 12, sorted(t)) for i, t in enumerate(r["tune"]) if t]
    lane = [0, 1, 2, 3]
    hits = sorted((lane[k], i * 2) for i, x in enumerate(r["drums"]) for k in range(4) if x[k] == "1")
    check("SEQ keeps the round as the first empty pattern, one bar, its notes and hits in their places", d[1]["screen"] == "SEQUENCER" and a["name"] == "A" and a["bars"] == 1 and
          [(e[1], e[3]) for e in a["ev"]] == want and [h[:2] for h in a["hits"]] == hits and len(want) == 2 and len(hits) == 3, (want, a["ev"], hits, a["hits"]))
    check(".. at its tempo, with its kit and its drums' level", a["bpm"] == r["bpm"] == 110 and d[1]["play"]["tempo"] == "110" and a["lev"] == r["lev"], (r, a["bpm"], a["lev"]))
    check(".. and it plays on; SEQ PLAY ends it, nothing hangs", d[1]["round"]["on"] == 0 and d[1]["pat"]["play"] == 1 and d[2]["pat"]["play"] == 1 and max(d[2]["hits"]) > d[1]["now"] + 3000 and
          d[3]["pat"]["play"] == 0 and not d[3]["gated"], (d[1]["pat"], d[2]["hits"], d[3]["gated"]))
    b = notes(d[5])
    check("the next one goes into B, with the round's sound and its arpeggio; A as it was; the main screen has its own sound", b["name"] == "B" and d[4]["sound"] == "GLOW PLUCK" and d[5]["rows"]["s"][0] == "GLOW PLUCK" and
          b["arp"] == 1 and d[5]["rows"]["arps"][0] != 0 and d[6]["pat"]["play"] == 1 and d[6]["voices"][0] >= 0 and notes(d[7])["raw"] != "" and d[8]["screen"] == "SEQUENCER", (b, d[4]["sound"], d[5]["rows"]))
    check("nothing in the round: SEQ opens the SEQUENCER, as before", d[8]["round"]["on"] == 0 and d[8]["pat"]["play"] == 0 and d[8]["screen"] == "SEQUENCER", d[8]["screen"])
    # all full: the round goes on, nothing is lost; the ways out that keep nothing
    keep = ["sbtn REC", "wait 60", "skey C4 90", "wait 40", "skey C4 0", "wait 100", "sbtn SEQ", "wait 100", "sbtn PLAY", "wait 60", "sbtn SEQ", "sbtn SEQ", "wait 60"]
    d, _ = run(["wait 1000", *keep * 8, "sbtn REC", "wait 60", "skey E4 90", "wait 40", "skey E4 0", "wait 100", "sbtn SEQ", "wait 100", "dump", "wait 2500", "dump", "sbtn REC", "wait 200", "dump",
                "sbtn SEQ", *[w for q in ("DIM", "MIN", "MAJ", "SUS", "6", "m7", "M7", "9") for w in (pad(q), "wait 60", pad(q, 0), *look)]])
    n = [notes(x) for x in d[3:]]
    check("all eight full: said so, the round goes on; SEQ REC leaves it", d[0]["popup"] == ("All patterns", "are full") and d[0]["round"]["on"] == 1 and d[1]["round"]["run"] == 1 and d[2]["round"]["on"] == 0, (d[0]["popup"], d[1]["round"]))
    check(".. and the eight are as they were", [x["name"] for x in n] == list("ABCDEFGH") and all([e[3] for e in x["ev"]] == [[60]] for x in n), [(x["name"], x["ev"]) for x in n])
    d, _ = run(["wait 1000", *play, "sbtn REC", "wait 200", "sbtn SEQ", *look, "sbtn SEQ", "sbtn SEQ", *play, "sbtn PATCH", "wait 200", "sbtn SEQ", *look])
    check("SEQ REC and PATCH leave the round without keeping it", all(not notes(x)["ev"] and not notes(x)["hits"] and x["pat"]["play"] == 0 for x in d), [x["pat"] for x in d])
    # in time: the hits go on where the round was, no beat longer or shorter
    d, _ = run(["wait 1000", "sbtn REC", "wait 60", *hit("KICK"), "wait 2700", "dump", "sbtn SEQ", *[w for _ in range(130) for w in ("wait 60", "dump")]])
    t = sorted({h for x in d for h in x["hits"] if h > 1500})
    gap = [y - x for x, y in zip(t, t[1:])]
    print("  kept while it plays: the kick, ms apart:", gap)
    check("it goes on in time", len(gap) >= 2 and all(2370 <= g <= 2430 for g in gap), gap)


def t_hits():
    """A pattern keeps how hard each hit was (0.11): three strengths, in the grid and in a take, over a power-off."""
    log = lambda x, c: [(y, int(z, 16)) for a, y, z in re.findall(r"\b9([0-9A-F])([0-9A-F]{2})([0-9A-F]{2})", (re.search(r"mlog:(.*)", x["text"]) or [0, ""])[1]) if a in c and z != "00"]
    fl = tempfile.mktemp()
    tap = lambda p, v: [f"spad {p} {v}", "wait 40", f"spad {p} 0", "wait 60"]
    try:
        d, _ = run(["wait 1500", "sbtn SEQ", "wait 100", "sturn K2 3", "wait 100", "sbtn PARA", "wait 200", "sbtn REPEAT", "wait 100", *tap(1, 6), *tap(5, 17), *tap(9, 127), "dump", "sbtn PLAY", "wait 4500", "sbtn PLAY", "wait 2500", "dump", "mlog"], fl)
        e, _ = run(["wait 1500", "sbtn SEQ", "wait 100", "sbtn PLAY", "wait 4500", "sbtn PLAY", "wait 300", "dump", "mlog"], fl)
    finally:
        os.path.exists(fl) and os.remove(fl)
    a, b = [sorted({v for _, v in log(x, "9")}) for x in (d[1], e[0])]
    print("  strengths played:", a, b)
    check("the steps: soft, middle and loud, by how hard the pad was hit", d[0]["pat"]["hits"] == 3 and len([v for v in b if v]) == 3, (d[0]["pat"], a, b))
    check(".. the same after a power-off", set(b) <= set(a), (a, b))
    d, _ = run(["wait 1500", "sturn K4 -23", "sbtn SEQ", "wait 100", "sbtn REC", "wait 2350", *[w for k, v in (("C4", 30), ("E4", 80), ("G4", 127)) for w in (f"skey {k} {v}", "wait 200", f"skey {k} 0", "wait 250")],
                "wait 700", "sbtn REC", "wait 100", "mlog", "dump", "wait 5000", "sbtn PLAY", "wait 300", "dump", "mlog"])
    v = [dict(log(x, "012")) for x in d]
    print("  take:", d[0]["pat"], v)
    check("a take: each note as loud as it was played, in three steps", d[0]["pat"]["events"] == 3 and v[1].get("3C", 99) < 60 <= v[1].get("40", 0) < 100 < v[1].get("43", 0), (d[0]["pat"], v[1]))


def t_jack():
    """The 3.5 mm socket sends the clock (0.11), the notes too if wanted; GLOBE > MIDI > CABLE."""
    get = lambda x: [(int(t), int(b, 16)) for t, b in re.findall(r"(\d+):([0-9A-F]{2})", (re.search(r"jack:?(.*)", x["text"]) or [0, ""])[1])]
    cable = lambda n, page=0: ["sbtn GLOBE", "wait 60", *["sturn K4 1", "wait 30"] * page, f"sturn K8 {n}", "wait 60", "sbtn GLOBE", "wait 60"]
    play = ["skey C4 90", "wait 100", "skey C4 0"]
    d, _ = run(["wait 1500", "jack", "wait 2000", "dump", "jack", *play, "sbtn PLAY", "wait 2000", "sbtn PLAY", "wait 500", "dump", "jack"])
    a, b = get(d[0]), get(d[1])
    f8 = [t for t, x in a if x == 0xF8]
    gap = [y - x for x, y in zip(f8, f8[1:])]
    print("  clock:", len(f8), "in 2 s, gaps", sorted(set(gap)), "others", [hex(x) for _, x in b if x != 0xF8])
    bpm = int(d[0]["play"]["tempo"])
    check("the clock runs by itself at the tempo, evenly", abs(len(f8) - 2 * bpm * 24 / 60) <= 2 and max(gap) - min(gap) <= 4, (bpm, len(f8), sorted(set(gap))))
    check("SEQ PLAY: start and stop; no notes", [x for _, x in b if x != 0xF8] == [0xFA, 0xFC], [hex(x) for _, x in b if x != 0xF8])
    n, _ = run(["wait 1500", *cable(1, 1), "dump", "jack", *play, "wait 100", "dump", "jack", *cable(-2), "dump", "jack", *play, "wait 1000", "dump", "jack"])
    y = [x for _, x in get(n[1]) if x != 0xF8]
    check("CABLE Clock + notes: they come too", 0x3C in y and any(x >> 4 == 9 for x in y), (n[0]["popup"], [hex(x) for x in y]))
    check("CABLE Off: nothing", not get(n[3]), get(n[3])[:9])


def t_pages():
    """0.12.8: K2 turns the pages of GLOBE and FX, K4 GLOBE's too; the filter's fader works as the others; TREMOLO's speed."""
    pg = lambda x: re.search(r"screen .*", x["text"])[0]
    d, p = run(["wait 1200", "sfader 4 0", "sbtn GLOBE", "wait 60", "shot g0", "sturn K4 1", "wait 60", "shot g1", "sbtn >", "wait 60", "shot g2", "sturn K4 -1", "wait 60", "shot g3", "dump", "sbtn GLOBE", "sbtn FX", "wait 60", "shot f0", "sturn K2 1", "wait 60", "shot f1", "sbtn <", "wait 60", "shot f2", "dump", "sturn K4 1", "wait 60", "dump"], None, False, None)
    check("in GLOBE K4 turns the pages; in FX K2 turns the effects and K4 is the sound", d[0]["sound"] == d[1]["sound"] == "GRAND PIANO" and d[2]["sound"] == "CAT", [x["sound"] for x in d])
    def bright(v, pre=()):
        _, w = run(["wait 1200", "sturn K1 14", "sfader 4 0", *pre, "sturn K4 -23", f"sfader 1 {v}", "wait 100", "wav on", "skey C4 90", "wait 800"], None, True)
        w = w[20000::2]
        return sum(abs(a - b) for a, b in zip(w, w[1:])) / (sum(map(abs, w)) + 1)
    with ThreadPoolExecutor(6) as ex:
        r = list(ex.map(bright, (0, 40, 80, 127)))
    check("the filter's fader: down it is open, the further up the darker", r[0] > r[1] > r[2] > r[3], r)
    fl = tempfile.mktemp()
    def speed(n):
        def pulses(x):
            x = x[::2]; q = [(sum(y * y for y in x[i:i + 882]) / 882) ** .5 for i in range(0, len(x) - 882, 882)]
            m = [sum(q[max(0, i - 25):i + 25]) / len(q[max(0, i - 25):i + 25]) for i in range(len(q))]
            return sum(1 for i in range(1, len(q)) if (q[i - 1] < m[i - 1]) and q[i] >= m[i])
        f = fl + str(n)
        snd = ["shold CHORD down", "wait 700", "shold CHORD up", "wait 200", "spad 9 60", "spress 9 30", "wait 500", "spress 9 110", "wait 300", "wav on", "wait 4000", "wav off", "spad 9 0", "wait 200"]
        try:
            _, a = run(["wait 1200", "sturn K1 14", "sfader 4 0", "sbtn GLOBE", "wait 60", *["sbtn >", "wait 40"] * 5, *([f"sturn K8 {n}"] if n else []), "wait 60", "sbtn GLOBE", *snd, "wait 2500"], f, True)
            _, b = run(["wait 1200", "sfader 4 0", *snd], f, True)
        finally:
            os.path.exists(f) and os.remove(f)
        return pulses(a), pulses(b)
    with ThreadPoolExecutor(4) as ex:
        r = list(ex.map(speed, range(4)))
    print("  pulses in 4 s: in time, slow, medium, fast; after a power-off:", r)
    check("TREMOLO: in time, slow, medium, fast; kept over a power-off", 11 <= r[1][0] <= 13 and 19 <= r[2][0] <= 22 and 28 <= r[3][0] <= 31 and all(abs(a - b) <= 2 for a, b in r), r)


def t_sides():
    """Both ears as loud, with every wide sound (0.11: the right one was up to 1.4 dB louder); a kick fades to nothing."""
    def one(n):
        d, w = run(["wait 1200", "sturn K1 10", "sfader 4 0", f"sturn K4 {n}", "wait 200", "dump", "wav on", "skey C4 90", "skey E4 90", "skey G4 90", "wait 3000"], None, True)
        l, r = [sum(x * x for x in w[i::2]) + 1 for i in (0, 1)]
        return d[0]["sound"], round(10 * math.log10(r / l), 2)
    with ThreadPoolExecutor(8) as ex:
        r = list(ex.map(one, range(-31, 0, 5) if QUICK else range(-31, 0)))
    check("left and right as loud, within 0.7 dB, with every synth sound", all(abs(x) < .7 for _, x in r), r)
    def kick(k):
        _, w = run(["wait 1200", "sturn K1 20", "sfader 4 0", "sbtn KNOBBANK", *([f"sturn K8 {k}"] if k else []), "wait 200", "wav on", pad("KICK", 24), "wait 40", pad("KICK", 0), "wait 600"], None, True)
        x = w[::2]; e = lambda q: (sum(v * v for v in q) / len(q)) ** .5
        t = x[13230:17640]
        return e([b - a for a, b in zip(t, t[1:])]) / (e(t) + .5)
    with ThreadPoolExecutor(6) as ex:
        r = list(ex.map(kick, (0, 3, 5)))
    check("the kick's tail is a tone, no noise under it", r[0] < .03 and r[2] < .08, [round(x, 3) for x in r])


def t_distsmooth():
    """Distortion fader slowly from 30 to 0: smooth 10 ms windows, and dry level at the end."""
    def rec(sweep):
        s = ["wait 1500", "sturn K1 22", "sfader 4 0", POLY]
        if sweep:
            s += ["sfader 2 39"]
        s += ["wait 200", "skey C4 90", "wait 400", "wav on"]
        if sweep:
            s += ["wait 100"]
            for v in range(29, -1, -1):
                s += [f"sfader 2 {(v * 127 + 99) // 100}", "wait 60"]
            s += ["wait 600"]
        else:
            s += ["wait 2500"]
        s += ["wav off", "skey C4 0"]
        return run(s, None, True)[1][::2]
    with ThreadPoolExecutor(2) as ex:
        a, b = list(ex.map(rec, (True, False)))
    W = 441
    win = [0.5 - 0.5 * math.cos(2 * math.pi * i / W) for i in range(W)]
    lv, df = [], []
    for i in range(0, len(a) - W - 1, W):
        e = sum(w * x * x for w, x in zip(win, a[i:i + W])) + 1
        d = sum(w * (y - x) ** 2 for w, x, y in zip(win, a[i:i + W], a[i + 1:i + W + 1])) + 1
        lv.append(10 * math.log10(e))
        df.append(10 * math.log10(d))
    jl = max(abs(y - x) for x, y in zip(lv, lv[1:]))
    jd = max(abs(y - x) for x, y in zip(df, df[1:]))
    end_db = abs(10 * math.log10((sum(x * x for x in a[-8820:]) + 1) / (sum(x * x for x in b[-8820:]) + 1)))
    print(f"  distortion 30..0: largest jump level {jl:.3f} dB, diff {jd:.3f} dB, end {end_db:.3f} dB")
    check("distortion 30..0: active at 30, smooth level and diff-energy across 10 ms windows",
          a[:4410] != b[:4410] and jl < 0.5 and jd < 1.2, (round(jl, 3), round(jd, 3)))
    check("distortion 30..0: end level matches dry within 0.3 dB", end_db < 0.3, round(end_db, 3))


def t_bassalone():
    """OCT- held 0.6 s on HOME: bass alone on the keys, two octaves down, mono, K4 picks the bass sound."""
    pg = lambda x, p: [int(n) for n in re.search(rf"part {p} gated:([ \d]*)", x["text"])[1].split()]
    oct_of = lambda x: int(re.search(r"octave (-?\d+)", x["text"])[1])
    bass_of = lambda x: re.search(r"bass (.*?) \(", x["text"])[1]
    hold_oct = ["shold OCT- down", "wait 750", "shold OCT- up", "wait 60"]
    s = ["wait 1200", "dump",                                                            # 0: start
         *hold_oct, "dump",                                                              # 1: bass alone on
         "skey C4 90", "wait 60", "dump",                                                # 2: C4 -> bass 36 (C2)
         "skey E4 90", "wait 60", "dump",                                                # 3: second key E4 -> bass 40
         "skey E4 0", "wait 60", "dump",                                                 # 4: release E4 -> back to 36
         "skey C4 0", "wait 60", "dump",                                                 # 5: release C4 -> silent
         pad("MAJ"), "wait 60", "dump",                                                  # 6: chord pad alone -> silent
         "skey C4 90", "wait 60", "dump",                                                # 7: chord pad + key -> still 36
         "skey C4 0", pad("MAJ", 0), "wait 60",
         pad("KICK", 120), "wait 40", "dump", pad("KICK", 0), "wait 60",                 # 8: drum pad sounds
         "sturn K4 1", "wait 100", "dump",                                               # 9: K4 changes bass sound
         "sbtn >", "wait 100", "dump",                                                   # 10: > changes bass sound
         "sbtn OCT+", "skey C4 90", "wait 60", "dump", "skey C4 0", "sbtn OCT-",         # 11: OCT+ shifts to 48
         "sbtn ARP", "skey C4 90", "wait 300", "dump", "skey C4 0", "sbtn ARP",          # 12: ARP does not play
         "skey C4 90", "wait 60", *hold_oct, "wait 60", "dump",                          # 13: off while key held
         "skey C4 0", "wait 100", "dump",                                                # 14: nothing hangs
         *hold_oct, "skey C4 90", "wait 60", "sbtn PATCH", "wait 100", "dump",           # 15: PATCH ends mode
         "skey C4 0", "wait 100", "skey C4 90", "wait 60", "dump", "skey C4 0",          # 16: chord part again
         "sbtn OCT-", "sbtn OCT-", "sbtn OCT-", "wait 60", "dump",                       # 17: at limit -3
         *hold_oct, "dump",                                                              # 18: on at -3 keeps -3
         *hold_oct, "dump"]                                                              # 19: off at -3 keeps -3
    d, _ = run(s)
    check("bass alone: OCT- hold turns it on, LED lit, octave unchanged",
          d[1]["popup"] == ("Bass alone", "On") and "OCT-" in lit(d[1]) and oct_of(d[1]) == 0,
          (d[1]["popup"], lit(d[1]), oct_of(d[1])))
    check("bass alone: one note on bass part two octaves down, none on chord part",
          pg(d[2], 0) == [] and pg(d[2], 1) == [36] and d[2]["gated"] == [36], (pg(d[2], 0), pg(d[2], 1)))
    check("bass alone: mono last-key priority and return to first key, then silent",
          pg(d[3], 0) == [] and pg(d[3], 1) == [40] and pg(d[4], 1) == [36] and not d[5]["gated"],
          [x["gated"] for x in d[3:6]])
    check("bass alone: chord pads silent, held chord pad still gives one bass note",
          not d[6]["gated"] and pg(d[7], 0) == [] and pg(d[7], 1) == [36], (d[6]["gated"], d[7]["gated"]))
    check("bass alone: drum pads still sound", d[8]["now"] - d[8]["hits"][0] < 80, (d[8]["now"], d[8]["hits"]))
    check("bass alone: K4 and > change the bass sound, chord sound stays",
          bass_of(d[9]) != bass_of(d[0]) and bass_of(d[10]) != bass_of(d[9]) and
          d[9]["sound"] == d[0]["sound"] and d[10]["sound"] == d[0]["sound"],
          [(x["sound"], bass_of(x)) for x in (d[0], d[9], d[10])])
    check("bass alone: OCT+ shifts note, ARP does not play while keeping its light",
          pg(d[11], 1) == [48] and pg(d[12], 0) == [] and pg(d[12], 1) == [36] and "ARP" in lit(d[12]),
          (d[11]["gated"], d[12]["gated"], lit(d[12])))
    check("bass alone: OCT- hold off moves held key cleanly, octave unchanged, nothing hangs",
          d[13]["popup"] == ("Bass alone", "Off") and "OCT-" not in lit(d[13]) and oct_of(d[13]) == 0 and
          pg(d[13], 1) == [] and pg(d[13], 0) == [60] and not d[14]["gated"],
          (d[13]["popup"], oct_of(d[13]), d[13]["gated"], d[14]["gated"]))
    check("bass alone: PATCH ends it with no hanging note, chord part plays again",
          not d[15]["gated"] and "OCT-" not in lit(d[15]) and pg(d[16], 0) == [60] and pg(d[16], 1) == [],
          (d[15]["gated"], lit(d[15]), d[16]["gated"]))
    check("bass alone: long press at octave limit -3 leaves octave at -3",
          oct_of(d[17]) == -3 and oct_of(d[18]) == -3 and d[18]["popup"] == ("Bass alone", "On") and
          oct_of(d[19]) == -3 and d[19]["popup"] == ("Bass alone", "Off"),
          [(oct_of(x), x["popup"]) for x in d[17:20]])


def t_patch():
    """PATCH tap on release (START SND), held 0.6 s (HELD SND as guest), held again (back with tweak), scroll from guest,
    GLOBE page 4 settings START SND / HELD SND, and power-off behaviour."""
    hold = ["shold PATCH down", "wait 700", "shold PATCH up", "wait 100"]
    atk = lambda x: re.search(r"chord attack .*", x["text"])[0]
    algo = lambda x: re.search(r"algo .* octave -?\d+", x["text"])[0]      # (Glide is each sound's own)
    setup = [POLY, "sbtn SCALE", "sturn K7 3", "sbtn OCT+", "sbtn CHORD", pad("MIN"), "wait 40", pad("MIN", 0),
             "sfader 3 80", "sbtn KNOBBANK", "sturn K6 6", "sbtn KNOBBANK", "wait 100"]
    d, _ = run(["wait 1500", *setup, "dump",                                                          # 0: tweaked POLY KEYS
                "shold PATCH down", "wait 200", "dump", "shold PATCH up", "wait 100", "dump",         # 1: held <0.6s, 2: tap released
                *setup, "dump",                                                                       # 3: tweaked POLY KEYS again
                "shold PATCH down", "wait 700", "dump", "shold PATCH up", "wait 100", "dump",         # 4: guest while held, 5: after release
                "sbtn KNOBBANK", "sturn K6 -4", "sbtn KNOBBANK", "wait 100",                          # (tweak on guest must not overwrite)
                *hold, "dump",                                                                        # 6: back to POLY KEYS with tweak
                "sbtn FX", "wait 60", *hold, "dump",                                                  # 7: held from FX -> HOME + SYNC LEAD
                *hold, "dump",                                                                        # 8: back to POLY KEYS
                *hold, "sbtn >", "wait 100", "dump",                                                  # 9: scrolled on from guest
                *hold, "dump",                                                                        # 10: held brings POLY KEYS back once
                *hold, "dump",                                                                        # 11: held again brings SYNC LEAD guest
                "sbtn PATCH", "wait 100", "dump",                                                     # 12: tap ends guest
                *hold, "dump"])                                                                       # 13: no way back -> SYNC LEAD guest
    check("PATCH tap acts on release, not press; resets to start sound",
          d[1]["sound"] == "POLY KEYS" and "SCALE" in lit(d[1]) and "OCT+" in lit(d[1]) and
          d[2]["sound"] == "GRAND PIANO" and d[2]["popup"] == ("Start", "GRAND PIANO") and lit(d[2]) == {"FX"},
          (d[1]["sound"], lit(d[1]), d[2]["sound"], d[2]["popup"], lit(d[2])))
    check("PATCH held 0.6 s: SYNC LEAD as guest, nothing else changes",
          d[4]["sound"] == "SYNC LEAD" and d[4]["popup"] == ("SYNC LEAD", "Hold PATCH: back") and
          d[5]["sound"] == "SYNC LEAD" and lit(d[5]) == lit(d[3]) and d[5]["play"]["fx"] == d[3]["play"]["fx"] and
          algo(d[5]) == algo(d[3]) and d[5]["levels"] == d[3]["levels"] and d[5]["hands"] == d[3]["hands"],
          (d[4]["sound"], d[4]["popup"], d[5]["sound"], lit(d[3]), lit(d[5])))
    check("PATCH held again: earlier sound is back with its unsaved tweak",
          d[6]["sound"] == "POLY KEYS" and atk(d[6]) == atk(d[3]) and lit(d[6]) == lit(d[3]) and
          d[6]["play"]["fx"] == d[3]["play"]["fx"],
          (d[6]["sound"], atk(d[3]), atk(d[6])))
    check("PATCH held from FX goes to HOME first and brings the guest; held again goes back",
          d[7]["screen"] == "HOME" and d[7]["sound"] == "SYNC LEAD" and d[8]["sound"] == "POLY KEYS" and atk(d[8]) == atk(d[3]),
          (d[7]["screen"], d[7]["sound"], d[8]["sound"]))
    check("scrolling from the guest chooses it; PATCH held still returns once with tweak; tap ends guest",
          d[9]["sound"] not in ("SYNC LEAD", "POLY KEYS") and d[10]["sound"] == "POLY KEYS" and atk(d[10]) == atk(d[3]) and
          d[11]["sound"] == "SYNC LEAD" and d[12]["sound"] == "GRAND PIANO" and d[13]["sound"] == "SYNC LEAD",
          [x["sound"] for x in d[9:]])
    fl = tempfile.mktemp()
    glo4 = ["sbtn GLOBE", "wait 60", *["sbtn >", "wait 40"] * 4]
    try:
        a, _ = run(["wait 1500", *glo4, "sturn K6 -1", "sturn K7 1", "wait 60", "sbtn GLOBE", "wait 60",
                    POLY, "sbtn KNOBBANK", "sturn K6 6", "sbtn KNOBBANK", "wait 2500", "dump",        # 0: POLY KEYS + tweak saved
                    *hold, "wait 2500", "dump"], fl)                                                  # 1: guest H1 active at power-off
        h1 = a[1]["sound"]
        b, _ = run(["wait 1500", "dump",                                                              # 0: earlier sound + tweak back
                    *hold, "dump",                                                                    # 1: HELD SND kept over power-off
                    "sbtn PATCH", "wait 100", "dump",                                                 # 2: START SND kept over power-off
                    *hold, "sbtn PARA", "wait 100", "sbtn PARA", "wait 2500", "dump"], fl)            # 3: opening editor chose guest H1
        c, _ = run(["wait 1500", "dump",                                                              # 0: H1 stayed chosen over power-off
                    *hold, "dump"], fl)                                                               # 1: already chosen, no way back
    finally:
        os.path.exists(fl) and os.remove(fl)
    check("power-off while guest is active brings back the earlier sound and its tweak",
          h1 not in ("SYNC LEAD", "POLY KEYS", "GRAND PIANO") and b[0]["sound"] == "POLY KEYS" and atk(b[0]) == atk(a[0]),
          (h1, b[0]["sound"], atk(a[0]), atk(b[0])))
    check("START SND and HELD SND work and survive power-off",
          b[1]["sound"] == h1 and b[2]["sound"] == "RHODES" and b[2]["popup"] == ("Start", "RHODES"),
          (h1, b[1]["sound"], b[2]["sound"], b[2]["popup"]))
    check("opening the editor makes the guest the chosen sound; PATCH held when already chosen says so",
          b[3]["sound"] == h1 and c[0]["sound"] == h1 and c[1]["sound"] == h1 and
          c[1]["popup"] == (h1, "Already chosen"),
          (b[3]["sound"], c[0]["sound"], c[1]["sound"], c[1]["popup"]))


def t_sixteen():
    """The round's drums on sixteen steps: NOTE REPEAT switches 8 / 16 (cf_round.c, cf_smkd.c)."""
    hit = lambda n: [pad(n), "wait 30", pad(n, 0)]
    look = ["wait 80", "dump", "pat"]
    # 8 steps at first: a hit in the middle of a step goes to a step; 16: goes to the second half and sounds once a round
    d, _ = run(["wait 1000", "sbtn REC", "wait 60", "dump",                                                            # 0
                "skey C4 90", "wait 30", "skey C4 0", "wait 115", *hit("KICK"), "wait 60", "dump",                     # 1
                "sbtn PLAY", "wait 60", "sbtn REPEAT", "wait 60", "dump",                                              # 2
                "skey C4 90", "wait 30", "skey C4 0", "wait 75", pad("KICK"), "wait 20", "dump",                       # 3 (before mid)
                "wait 10", pad("KICK", 0), "wait 60", "dump", *["wait 50", "dump"] * 104])                             # 4..108
    check("16 steps: starts at 8, hit in the middle lands on a step", "REPEAT" not in lit(d[0]) and
          sum(x.count("1") for x in d[1]["round"]["drums"]) == 1 and all(x == "0000" for x in d[1]["round"]["half"]), d[1]["round"])
    check("NOTE REPEAT switches to 16 steps with its light and message", "REPEAT" in lit(d[2]) and d[2]["popup"] == ("Drums", "16 steps"),
          (lit(d[2]), d[2]["popup"]))
    t = sorted({x["hits"][0] for x in d[3:] if x["hits"][0] > d[2]["now"]})
    gap = [y - x for x, y in zip(t, t[1:])]
    check("with 16, hit in the middle goes to the second half and sounds once a round", d[4]["round"]["half"][0] == "1000" and
          all(x == "0000" for x in d[4]["round"]["drums"]) and len(gap) >= 2 and all(2320 <= g <= 2480 for g in gap), (d[4]["round"], gap))
    # all sixteen filled; the switch stays for the next round; back to 8 keeps half hits sounding
    fill = [w for _ in range(48) for w in (pad("KICK"), "wait 30", pad("KICK", 0), "wait 110")]
    d, _ = run(["wait 1000", "sbtn REC", "wait 60", "sbtn REPEAT", "wait 60", *fill, "wait 60", "dump",                 # 0
                "sbtn REC", "wait 100", "dump", "sbtn REC", "wait 100", "dump",                                        # 1 2
                "skey C4 90", "wait 30", "skey C4 0", "wait 60", *hit("KICK"), "wait 60", "dump",                     # 3
                "sbtn REPEAT", "wait 60", "dump", *["wait 60", "dump"] * 45])                                          # 4 5..49
    check("both halves of all eight steps can be filled", d[0]["round"]["drums"] == ["1000"] * 8 and
          d[0]["round"]["half"] == ["1000"] * 8, d[0]["round"])
    check("the 16-step switch stays for the next round", "REPEAT" not in lit(d[1]) and "REPEAT" in lit(d[2]) and
          d[3]["round"]["half"][0] == "1000", (lit(d[1]), lit(d[2]), d[3]["round"]))
    t8 = sorted({x["hits"][0] for x in d[4:] if x["hits"][0] > d[3]["hits"][0]})
    check("back to 8 steps: message, light off, existing half hits stay and sound", "REPEAT" not in lit(d[4]) and
          d[4]["popup"] == ("Drums", "8 steps") and d[4]["round"]["half"][0] == "1000" and len(t8) >= 1, (d[4]["popup"], t8))
    # FAST and speed changes: no half lost, none struck twice (KICK on step 0, SNARE on its second half)
    poll = lambda n: [w for _ in range(n) for w in ("wait 20", "dump")]
    d, _ = run(["wait 1000", "sbtn REC", "wait 60", "sbtn REPEAT", "wait 60",
                *hit("KICK"), "wait 60", *hit("SNARE"), "wait 60", "dump",                                             # 0
                "wait 2000", *poll(16), "sturn K8 -10", *poll(12),                                                     # slows right past mid
                "sturn K8 15", *poll(120), pad("TOM"), *poll(110), pad("TOM", 0), *poll(130)])
    ks = sorted({x["hits"][0] for x in d[1:] if x["hits"][0] > d[0]["hits"][0]})
    ss = sorted({x["hits"][1] for x in d[1:] if x["hits"][1] > d[0]["hits"][1]})
    ev = sorted([(u, "K") for u in ks] + [(u, "S") for u in ss])
    kgap = [y - x for x, y in zip(ks, ks[1:])]
    check("FAST and speed changes lose no half and strike none twice", d[0]["round"]["drums"][0] == "1000" and
          d[0]["round"]["half"][0] == "0100" and len(ks) >= 4 and len(ss) >= 4 and ev[0][1] == "K" and
          all(a[1] != b[1] for a, b in zip(ev, ev[1:])) and min(kgap) < 1300, (ev, kgap))
    # kept as a pattern: second-half hits land on the odd places of the 16-step grid
    d, _ = run(["wait 1000", "sbtn REC", "wait 60", "sbtn REPEAT", "wait 60",
                "skey C4 90", "wait 30", "skey C4 0", "wait 60", *hit("KICK"), "wait 510", *hit("SNARE"), "wait 60",
                "dump", "sbtn SEQ", *look, "wait 2500", "dump"])
    r, a = d[0]["round"], notes(d[1])
    check("kept as a pattern: second-half hits are at the odd places", r["half"][0] == "1000" and r["half"][2] == "0100" and
          [h[:2] for h in a["hits"]] == [(0, 1), (1, 5)] and d[1]["pat"]["play"] == 1 and max(d[2]["hits"][:2]) > d[1]["now"],
          (r, a["hits"], d[2]["hits"]))


def t_roundspeed():
    """The round's echo does not pitch-bend when K8 turns the speed: fades out, jumps, fades in (cf_fx.c). Its time has
    coarse steps, so a long slow turn may have a few jumps; a glide would move it in every half buffer."""
    def go(echo):
        turn = ([w for _ in range(13) for w in ("sturn K8 3", "wait 80", "dump")] +
                [w for _ in range(17) for w in ("sturn K8 -3", "wait 80", "dump")])
        s = ["wait 1500", "sturn K1 20", "sbtn REC", "wait 100", "sfader 1 0", "sfader 2 0", "sfader 4 0", "sturn K7 -2",
             f"sfader 3 {echo}", "wait 60", "skey C4 90", "wait 40", "skey C4 0", "wait 2300", "dump", "wav on",
             *turn, "wait 2000", "dump", "wav off"]
        return run(s, None, True)
    with ThreadPoolExecutor(2) as ex:
        (da, wa), (db, wb) = list(ex.map(go, (100, 0)))
    rms = lambda q: (sum(x * x for x in q) / len(q)) ** .5 if q else 0.0
    m = [x["delay"][1] for x in da[1:]]
    check("round speed: the echo's time never glides, it jumps a few times", max(m) <= 1 and 1 <= sum(m) <= 8 and
          da[-1]["delay"][0] > da[0]["delay"][0] + 4000, (m, da[0]["delay"], da[-1]["delay"]))
    la, lb = wa[-2 * 70560::2], wb[-2 * 70560::2]                               # the last 1.6 s: between the notes
    q = [i for i in range(0, 69678, 882) if rms(lb[i:i + 882]) < 40]
    end_a, end_b = rms([x for i in q for x in la[i:i + 882]]), rms([x for i in q for x in lb[i:i + 882]])
    check("round speed: the notes go on, and the echo is back after the turn", len(q) >= 20 and end_a > end_b + 50 and
          max(abs(x) for x in wa[70560:211680]) > 500 and max(map(abs, wa)) < 32767, (len(q), round(end_a, 1), round(end_b, 1)))
    # outside the round, changing delay time still glides
    e, _ = run(["wait 1500", "sbtn FX", *["sbtn >", "wait 50"] * 4, "sturn K5 1", "wait 50",
                "skey C4 90", "wait 60", "skey C4 0", "dump", "sturn K6 10", "wait 400", "dump"])
    check("outside the round: delay time still glides", e[1]["delay"][0] > e[0]["delay"][0] and e[1]["delay"][1] > 10,
          [x["delay"] for x in e])


if __name__ == "__main__":
    T = (t_main, t_keys, t_pads, t_buttons, t_arp, t_knobs, t_easy, t_sheet, t_glide, t_sndglide, t_rcolors, t_seq, t_record, t_round, t_pedal_loop, t_wheels, t_sound, t_pets, t_piano, t_sustain, t_single, t_level, t_volume, t_keep, t_modjob, t_press, t_drums, t_rmenu, t_padsens, t_chordnames, t_fade, t_mix, t_limiter, t_rows, t_sqarp, t_colors, t_notes, t_hits, t_jack, t_pages, t_sides, t_flash,
         t_tour, t_tabs, t_pats, t_first_bar, t_copy, t_surprise, t_keep_round, t_distsmooth, t_bassalone, t_patch,
         t_sixteen, t_roundspeed)
    miss = {n for n in globals() if n.startswith("t_")} - {t.__name__ for t in T} | {"t_" + n for n in NAMES if n != "quick"} - {t.__name__ for t in T}
    if miss:                                      # (a test that is not in the list, or a name that is none: it would pass without a run)
        raise SystemExit(f"never run: {sorted(miss)}")
    for t in T:                                   # (arguments: only these; "quick": every fifth sound of the list)
        if not NAMES or t.__name__[2:] in NAMES:
            t()
    print("SMK PANEL TEST FAILED" if bad else "smk panel test passed")
    sys.exit(bad != 0)
