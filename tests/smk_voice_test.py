#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Coral37 contributors
"""The sound changes under notes that still sound (RHODES, GRAND PIANO, CAT, DOG and their neighbours), in random playing,
with the memory checker on: nothing may be read or written outside its place, and no note may stay.
    python3 tests/smk_voice_test.py [RUNS]"""
import os
import random
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

EXE = "build/host/cf_headless_smk_asan"
RUNS = int(sys.argv[1]) if len(sys.argv) > 1 else 40
os.makedirs("build/host", exist_ok=True)
subprocess.run(["cc", "-O1", "-g", "-w", "-std=gnu11", "-fsanitize=address,bounds", "-fno-sanitize-recover=all", "-DBOARD_SMK37=1", "-Ifirmware/hal",
                "-Itools/emu/web/compat", "-Ibuild/gen", "-Ifirmware/src", "-DEMU_WEB", '-DFELUCCA_VERSION="CoralFlower dev"', "-o", EXE,
                "tools/emu/web/emu_web.c", "tools/emu/cf_headless.c"], check=True)


def play(seed):
    r = random.Random(seed)
    s, down = ["wait 1200", "shold PATCH down", "wait 800", "shold PATCH up"], set()
    names = [n + str(o) for o in (3, 4, 5) for n in ("C", "D", "D#", "F", "G", "A", "B")]
    for _ in range(90):
        x = r.random()
        if x < .5:
            k = r.choice(names)
            s.append(f"skey {k} {0 if k in down else r.randint(20, 127)}")
            down ^= {k}
        elif x < .72:
            s.append(r.choice(("sbtn <", "sbtn >")))
        elif x < .84:
            q = r.choice((5, 6, 7, 8, 13, 14, 15, 16))
            s += [f"spad {q} 100", f"wait {r.choice((20, 700))}", f"spad {q} 0"]
        elif x < .88:
            s += ["shold PATCH down", "wait 800", "shold PATCH up"]
        elif x < .9:
            s.append("sbtn PATCH")
        s.append(f"wait {r.choice((5, 20, 60, 200))}")
    s += [f"skey {k} 0" for k in down] + ["sbtn PATCH", "wait 1500", "dump"]
    with tempfile.TemporaryDirectory() as d:
        open(d + "/s", "w").write("\n".join(s) + "\n")
        p = subprocess.run([EXE, d + "/s", d], capture_output=True, encoding="latin-1", env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"})
    t = p.stdout + p.stderr
    err = re.search(r"(ERROR: AddressSanitizer: \S+|runtime error: .*)", t)
    where = re.search(r"#\d+ \S+ in (\w+ \S+)", t)
    return seed, p.returncode, err and err[1], where and where[1].split("/")[-1], [int(x) for x in re.findall(r"part \d: engine \d+ voices (\d+)", t)]


with ThreadPoolExecutor(6) as ex:
    R = list(ex.map(play, range(RUNS)))
BAD = [x for x in R if x[1]]
LEFT = [x[0] for x in R if not x[1] and (not x[4] or any(x[4]))]
print(f"smk voices: {RUNS} random runs over sound changes, {len(BAD)} with a memory fault", "FAIL" if BAD else "ok", BAD[:2] if BAD else "")
print("smk voices: no note stays after PATCH", "FAIL" if LEFT else "ok", LEFT)
sys.exit(1 if BAD or LEFT else 0)
