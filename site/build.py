#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Puts the web page together: python3 site/build.py OUT coral37-X.Y.Z.fwsc [SOURCE.zip]
OUT/index.html (what it is, download), install/, guide/, browser/, midi/ (from docs/*.md), play/ (desk), learn/ (teach), and de/ (the German pages, from docs/de/*.md)."""
import hashlib, html, re, shutil, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
OUT, PKG = Path(sys.argv[1]), Path(sys.argv[2]); SRC = Path(sys.argv[3]) if len(sys.argv) > 3 else None
VER = re.search(r"coral37-([\d.]+)\.fwsc", PKG.name)[1]
PAGES = {"INSTALL": ("install", "Install", "Installieren"), "PLAY": ("guide", "How to play", "So spielst du"), "BROWSER": ("browser", "In the browser", "Im Browser"), "MIDI": ("midi", "MIDI messages", "")}
WORDS = {"en": {"title": "Coral37: firmware for the SMK-37 Pro", "play": "Play", "learn": "Chords", "skip": "Skip to the content", "pages": "Pages", "toc": "On this page",
                "desc": "Free firmware for the M-VAVE SMK-37 Pro. One finger plays a chord, the pads show chords and drums in colours. Play it in the browser first.",
                "foot1": "Coral37 is free software under the GPL, version 3. It stands on Felucca by Leo Kuroshita, ChoralRoot by Quixotic7, CoralFlower by Danil Tokarev, and the SMK-37 port by Andrew Rasta.", "all": "All credits and licences",
                "foot2": 'Coral37 is not made, checked or supported by M-VAVE. "M-VAVE", "SMK-37" and "FM-1" are trademarks of their owners.', "source": "Source code on GitHub", "report": "Report a problem"},
         "de": {"title": "Coral37: Firmware für das SMK-37 Pro", "play": "Spielen", "learn": "Akkorde", "skip": "Zum Inhalt springen", "pages": "Seiten", "toc": "Auf dieser Seite",
                "desc": "Kostenlose Firmware für das M-VAVE SMK-37 Pro. Ein Finger spielt einen Akkord, die Pads zeigen Akkorde und Schlagzeug in Farben. Du kannst es zuerst im Browser spielen.",
                "foot1": "Coral37 ist freie Software unter der GPL, Version 3. Es baut auf Felucca von Leo Kuroshita, ChoralRoot von Quixotic7, CoralFlower von Danil Tokarev und dem SMK-37-Port von Andrew Rasta auf.", "all": "Alle Beteiligten und Lizenzen",
                "foot2": "Coral37 wird nicht von M-VAVE hergestellt, geprüft oder unterstützt. „M-VAVE“, „SMK-37“ und „FM-1“ sind Marken ihrer Eigentümer.", "source": "Quellcode auf GitHub", "report": "Ein Problem melden"}}


def inline(s, up="../"):
    keep = []
    def hold(x): keep.append(x); return "\0%d\0" % (len(keep) - 1)
    s = re.sub(r"`([^`]+)`", lambda m: hold("<code>%s</code>" % html.escape(m[1])), s)
    s = re.sub(r"<img [^>]*>", lambda m: hold(re.sub(r'src="(\.\./)?images/', 'loading="lazy" src="%simages/' % up, m[0])), s)
    s = html.escape(s, quote=False)
    s = re.sub(r"!\[([^\]]*)\]\((?:\.\./)?images/([^)]+)\)", lambda m: '<img loading="lazy" src="%simages/%s" alt="%s">' % (up, m[2], m[1]), s)
    def link(m):
        to = m[2]; f = re.fullmatch(r"(\.\./)?([A-Z]+)\.md(#.*)?", to)   # ../ from docs/de: the guide is only in English
        if f: to = "%s%s/%s" % (up if f[1] else "../", PAGES[f[2]][0], f[3] or "")
        return '<a href="%s">%s</a>' % (to, m[1])
    s = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", link, s)
    s = re.sub(r"(?<![\"=>])\bhttps://[^\s<)]+", lambda m: '<a href="%s">%s</a>' % (m[0], m[0]), s)
    s = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", s)
    return re.sub("\0(\\d+)\0", lambda m: keep[int(m[1])], s)


def slug(s): return re.sub(r"[^a-z0-9]+", "-", re.sub(r"[`*]", "", s).lower().translate({228: "ae", 246: "oe", 252: "ue", 223: "ss"})).strip("-")


def render(md, up="../"):
    """The Markdown that the guides use: titles, lists, tables, pictures, blocks of code, notes."""
    L, out, toc, i = md.split("\n"), [], [], 0
    while i < len(L):
        s = L[i]
        if not s.strip(): i += 1; continue
        if s.startswith("```"):
            j = i + 1
            while not L[j].startswith("```"): j += 1
            out.append('<pre tabindex="0">%s</pre>' % html.escape("\n".join(L[i + 1:j]))); i = j + 1; continue
        if m := re.match(r"(#+) (.*)", s):
            n = len(m[1]); toc += [(slug(m[2]), m[2])] if n == 2 else []
            out.append('<h%d id="%s">%s</h%d>' % (n, slug(m[2]), inline(m[2], up), n)); i += 1; continue
        if s.startswith("|"):
            rows = []
            while i < len(L) and L[i].startswith("|"): rows.append([c.strip() for c in L[i].strip().strip("|").split("|")]); i += 1
            out.append('<div class="wide" tabindex="0"><table><thead><tr>%s</tr></thead><tbody>%s</tbody></table></div>' % ("".join("<th>%s</th>" % inline(c, up) for c in rows[0]),
                       "".join("<tr>%s</tr>" % "".join("<td>%s</td>" % inline(c, up) for c in r) for r in rows[2:]))); continue
        if m := re.match(r"(\d+)\. |- ", s):
            tag, pat, items, first = ("ol", r"\d+\. ", [], m[1]) if m[1] else ("ul", r"- ", [], "1")
            while i < len(L) and re.match(pat, L[i]): items.append(re.sub("^" + pat, "", L[i])); i += 1
            out.append("<%s%s>%s</%s>" % (tag, ' start="%s"' % first if tag == "ol" and first != "1" else "", "".join("<li>%s</li>" % inline(x, up) for x in items), tag)); continue
        j = i
        while j < len(L) and L[j].strip() and not re.match(r"[#|`]|- |\d+\. ", L[j]): j += 1
        t = " ".join(L[i:j]); kind = "caution" if t.startswith(("**Caution:**", "**Achtung:**")) else "note" if t.startswith(("**Note:**", "**Hinweis:**")) else ""
        out.append("<p%s>%s</p>" % (' class="%s"' % kind if kind else "", inline(t, up))); i = j
    return "\n".join(out), toc


def page(name, title, body, up, g="en"):
    """up: the way to the first page of all; the page `name` is in OUT or, in German, in OUT/de"""
    w, de, own = WORDS[g], g == "de", "../" if name else ""
    nav = [("play", w["play"], up), ("learn", w["learn"], up), ("guide", PAGES["PLAY"][1 + de], own), ("install", PAGES["INSTALL"][1 + de], own)]
    links = "".join('<a href="%s%s/"%s>%s</a>' % (u, d, ' aria-current="page"' if d == name else "", t) for d, t, u in nav)
    if name != "midi": links += '<a class="lang" href="%s" lang="%s" hreflang="%s">%s</a>' % (((up or "./") + ("" if de else "de/") + (name + "/" if name else "")), *(("en", "en", "English") if de else ("de", "de", "Deutsch")))
    t = (R / "site/page.html").read_text(encoding="utf-8")
    for a, b in (("title", title), ("up", up), ("home", own or "./"), ("nav", links), ("lang", g), *((k, w[k]) for k in ("desc", "skip", "pages", "foot1", "foot2", "all", "source", "report")), ("body", body)): t = t.replace("{{%s}}" % a, b)
    return t


def main():
    if OUT.exists(): shutil.rmtree(OUT)
    OUT.mkdir(parents=True); shutil.copy(R / "site/style.css", OUT); shutil.copytree(R / "docs/images", OUT / "images")
    for a, b in (("play", "desk"), ("learn", "teach")): (OUT / a).mkdir(); shutil.copy(R / b / "index.html", OUT / a)
    q = OUT / "play/index.html"; t = q.read_text(encoding="utf-8"); assert t.count("../teach/index.html") == 1; q.write_bytes(t.replace("../teach/index.html", "../learn/").encode())
    data = PKG.read_bytes(); sums = [(hashlib.sha256(data).hexdigest(), PKG.name)]; (OUT / "files").mkdir(); (OUT / "files" / PKG.name).write_bytes(data)
    if SRC: shutil.copy(SRC, OUT / "files"); sums.append((hashlib.sha256(SRC.read_bytes()).hexdigest(), SRC.name))
    (OUT / "files/SHA256SUMS").write_text("".join("%s  %s\n" % x for x in sums)); shutil.copy(R / "LICENSE", OUT / "files/LICENSE.txt"); shutil.copy(R / "LICENSING.md", OUT / "files/LICENSING.txt")
    shutil.copytree(R / "LICENSES", OUT / "files/LICENSES")
    for g, out, home, docs in (("en", OUT, "home.html", R / "docs"), ("de", OUT / "de", "home.de.html", R / "docs/de")):
        de = g == "de"; up = "../" if de else ""; out.mkdir(exist_ok=True); body = (R / "site" / home).read_text(encoding="utf-8")
        for a, b in (("{{ver}}", VER), ("{{pkg}}", PKG.name), ("{{sum}}", sums[0][0]), ("{{kb}}", str(round(len(data) / 1000))), ("{{src}}", SRC.name if SRC else "")): body = body.replace(a, b)
        (out / "index.html").write_text(page("", WORDS[g]["title"], body, up, g), encoding="utf-8")
        for f, (d, *names) in PAGES.items():
            if de and not names[1]: continue
            b, toc = render((docs / (f + ".md")).read_text(encoding="utf-8"), "../" + up); (out / d).mkdir()
            side = '<nav class="toc" aria-label="%s"><ul>%s</ul></nav>' % (WORDS[g]["toc"], "".join('<li><a href="#%s">%s</a></li>' % (s, html.escape(x.replace("`", "").replace("**", ""))) for s, x in toc))
            (out / d / "index.html").write_text(page(d, names[de] + " · Coral37", '<div class="doc">%s<article>%s</article></div>' % (side, b), "../" + up, g), encoding="utf-8")
    (OUT / ".nojekyll").write_text("")
    for f in OUT.rglob("*.html"):                    # every link inside the page has a target
        for u in re.findall(r'(?:href|src)="([^"#:]+)(?:#[^"]*)?"', f.read_text(encoding="utf-8")) if f.parent.name not in ("play", "learn") else []:
            p = f.parent / u; assert p.is_file() or (p / "index.html").is_file(), (f, u)
        assert "{{" not in f.read_text(encoding="utf-8") or f.parent.name in ("play", "learn"), f
    print(OUT, sum(1 for _ in OUT.rglob("*")), "files")


main()
