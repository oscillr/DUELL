#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
# Copyright (C) 2026 OSCILL/R (DUELL)
"""{"version": "VER"} (VER is read from the file name; + LICENSE, LICENSING.md, LICENSES/: the
package holds JieLi SDK files under Apache-2.0, see LICENSING.md)"""
import argparse
import json
import re
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BASE = HERE.parent
ROOT = BASE.parent
BLOCKS, BLK, KEEP = 20, 0x30, 0x2F

def product_of(raw):
    return "".join(chr((m - i - 1) & 0xFF) for i in range(BLOCKS) if (m := raw[i * BLK + KEEP]) != 0x7D)

PKG_NAME = re.compile(r"duell-(\d+(?:\.\d+)+)(?:-beta|(-test\d+|-BENCHV\d+|-(?:test|bench)-\d{4}-\d{2}-\d{2}(?:-[b-z])?))?\.fwsc")

def version_of(name):
    m = PKG_NAME.fullmatch(name)
    return tuple(int(x) for x in m[1].split(".")) if m else None

def newest_package(folder):
    found = [p for p in folder.glob("duell-*.fwsc") if version_of(p.name)]
    return max(found, key=lambda p: version_of(p.name), default=None)

def check_package(pkg):
    raw = pkg.read_bytes()
    product = product_of(raw)
    if not re.fullmatch(r"FM-1_9\d\d", product):
        raise SystemExit(f"{pkg}: identity {product!r} is not a Felucca/DUELL package (FM-1_9xx)")
    return raw, product

def share(out, site, deck):
    """Every page gets the tags a shared link shows (its own title and description, the deck as picture), and the site a map."""
    from html import escape
    from PIL import Image
    im = Image.open(deck).convert("RGB")
    w, h = im.size
    cut = round(w * 630 / 1200)
    im.crop((0, (h - cut) // 2, w, (h - cut) // 2 + cut)).resize((1200, 630), Image.LANCZOS).save(out / "preview.jpg", quality=88)
    urls = []
    for p in sorted(out.rglob("*.html")):
        t = p.read_text(encoding="utf-8")
        title = re.search(r"<title>(.*?)</title>", t)
        desc = re.search(r'<meta name="description" content="(.*?)">', t)
        if not title or not desc:
            continue
        url = site + p.relative_to(out).as_posix().removesuffix("index.html")
        urls.append(url)
        tags = "".join(f'\n<meta property="{k}" content="{v}">' for k, v in (
            ("og:type", "website"), ("og:url", url), ("og:title", title[1]), ("og:description", desc[1]), ("og:image", site + "preview.jpg"),
            ("og:image:width", "1200"), ("og:image:height", "630"), ("og:image:alt", "DUELL by OSCILL/R")))
        p.write_text(t.replace(title[0], title[0] + tags + '\n<meta name="twitter:card" content="summary_large_image">', 1), encoding="utf-8")
    (out / "sitemap.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n'
        + "".join(f"<url><loc>{escape(u)}</loc></url>\n" for u in urls) + "</urlset>\n", encoding="utf-8")

def main():
    ap = argparse.ArgumentParser(description="Make the DUELL site folder")
    ap.add_argument("out", nargs="?", default=str(ROOT / "site"))
    ap.add_argument("--pkg")
    ap.add_argument("--emu")
    ap.add_argument("--smk", action="append", default=[], help="the SMK-37 packages (duell-<version>-smk37-<model>.fwsc), next to the installer as duell-latest-smk37-<model>.fwsc")
    a = ap.parse_args()
    out = Path(a.out).resolve()
    pkg = Path(a.pkg) if a.pkg else (newest_package(BASE / "build") or BASE / "build" / "duell-none.fwsc")
    emu = Path(a.emu) if a.emu else (BASE / "build" / "emu")
    if a.pkg and not pkg.is_file():
        raise SystemExit(f"--pkg {pkg}: no such file")
    if a.emu and not (emu / "index.html").is_file():
        raise SystemExit(f"--emu {emu}: no index.html in it")
    if out in (ROOT, BASE, HERE) or out == Path(out.anchor):
        raise SystemExit(f"refusing to use {out} as the output folder")
    if out.exists():
        shutil.rmtree(out)
    inst = out / "install"
    inst.mkdir(parents=True)
    (out / ".nojekyll").write_text("", encoding="utf-8")
    shutil.copy(HERE / "landing.html", out / "index.html")
    for js in ("fm1pkg.js", "fm1ota.js", "fm1backup.js", "installer_state.js", "brand.css", "header.css", "site.css", "site.js"):
        shutil.copy(HERE / js, out / js)

    for d in ("home", "manual"):
        shutil.copytree(HERE / d, out / d, ignore=shutil.ignore_patterns(".DS_Store"))
    shutil.copytree(HERE / "editor", out / "editor", ignore=shutil.ignore_patterns(".DS_Store"))
    if (HERE / "cheatsheet").is_dir():
        shutil.copytree(HERE / "cheatsheet", out / "cheatsheet", ignore=shutil.ignore_patterns(".DS_Store"))

    for d in ("midi", "banks"):
        if (HERE / d).is_dir():
            shutil.copytree(HERE / d, out / d, ignore=shutil.ignore_patterns(".DS_Store"))

    html = (HERE / "install" / "index.html").read_text(encoding="utf-8")
    note = "no package: the installer says \"Build not yet attached\""
    if pkg.is_file():
        raw, product = check_package(pkg)
        ver = version_of(pkg.name)
        if not ver:
            raise SystemExit(f"{pkg.name}: the file name must be duell-<version>-beta.fwsc (the version is read from it)")
        vtxt = ".".join(map(str, ver)) + (PKG_NAME.fullmatch(pkg.name)[2] or "")
        shutil.copy(pkg, inst / pkg.name)
        if pkg.name != "duell-latest.fwsc":
            shutil.copy(pkg, inst / "duell-latest.fwsc")
        (inst / "duell-version.json").write_text(json.dumps({"version": vtxt}) + "\n", encoding="utf-8")
        note = f"{pkg.name} ({len(raw)} B, {product}), version {vtxt}, also duell-latest.fwsc + duell-version.json"
    for sp in map(Path, a.smk):
        m = re.fullmatch(r"duell-[0-9.]+-smk37-(pro|elite|mke)\.fwsc", sp.name)
        sprod = product_of(sp.read_bytes())
        if not m or not re.fullmatch(r"(SMK-37 Pro|SMK-37 Elite|MKE-P37)_9\d\d", sprod):
            raise SystemExit(f"{sp}: not a DUELL SMK-37 package (duell-<version>-smk37-<model>.fwsc, identity <model>_9xx; it is {sprod!r})")
        shutil.copy(sp, inst / sp.name)
        shutil.copy(sp, inst / f"duell-latest-smk37-{m[1]}.fwsc")
        note += f"; {sp.name} ({sprod})"
    (inst / "index.html").write_text(html, encoding="utf-8")
    lic = BASE / "LICENSES"        # the package holds JieLi SDK files (Apache-2.0): the licence texts travel with it
    (inst / "LICENSES").mkdir()
    names = sorted(f.name for f in lic.glob("*.txt"))
    for n in names:
        shutil.copy(lic / n, inst / "LICENSES" / n)
    (inst / "LICENSES" / "index.html").write_text(
        '<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>DUELL licences</title>'
        '<style>main { max-width: 600px; margin: 0 auto; padding: 0 16px 64px; }</style><link rel="stylesheet" href="../../brand.css">'
        '<header class="brandhead"><img class="logo" src="../../editor/img/duell-logo-white.png" alt="DUELL">'
        '<img class="desc" src="../../editor/img/multimorphing-bitimbral-white.png" alt="MultiMorphing Bitimbral Synthesizer by OSCILL/R"></header>'
        '<main><h1>Licence texts</h1><ul>'
        + "".join(f'<li><a href="{n}">{n}</a></li>' for n in names)
        + '</ul><p><a href="../LICENSING.md">LICENSING.md</a> · <a href="../LICENSE">LICENSE (GPL-3.0)</a> · '
          '<a href="https://github.com/oscillr/DUELL">Source code</a></p></main>\n', encoding="utf-8")
    for doc, src in (("LICENSE", ROOT / "LICENSE"), ("LICENSING.md", BASE / "LICENSING.md")):
        shutil.copy(src, inst / doc)

    if (BASE / "web" / "words").is_dir():
        shutil.copytree(BASE / "web" / "words", out / "words")

    if (emu / "index.html").is_file():
        shutil.copytree(emu, out / "emu", ignore=shutil.ignore_patterns("native.f32", "native_check*", ".DS_Store"))
        enote = f"from {emu}"
    else:
        (out / "emu").mkdir()
        (out / "emu" / "index.html").write_text(
            '<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">'
            "<title>DUELL emulator</title>"
            '<body style="font:16px/1.6 -apple-system,Helvetica,Arial,sans-serif;max-width:600px;margin:48px auto;padding:0 16px">'
            "<h1>DUELL</h1><p>MultiMorphing Bitimbral Synthesizer<br>by OSCILL/R</p>"
            "<p><b>The browser emulator is not attached yet.</b> It appears here when a release carries it.</p>"
            '<p><a href="../">Back</a> · <a href="https://github.com/oscillr/DUELL/releases">Releases</a> · '
            '<a href="https://github.com/oscillr/DUELL#try-it">Build it yourself</a></p></body>\n', encoding="utf-8")
        enote = "no emulator: placeholder page"
    share(out, "https://oscillr.github.io/DUELL/", ROOT / "docs" / "duell-deck.png")
    print(f"site: {out}\n  installer: {note}\n  emu: {enote}")

if __name__ == "__main__":
    sys.exit(main())
