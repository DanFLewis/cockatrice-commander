#!/usr/bin/env python3
"""Convert Cockatrice .cod decks (or a plain `N Card Name` list) to docs/priority-decks/<slug>.txt.

Usage:
  cod_to_priority_deck.py DECK.cod [DECK2.cod ...] [-o DIR] [--url URL] [--submitted-by @user] [--issue REPO#N]
  cod_to_priority_deck.py --hash FILE.txt ...

Stdlib only. A deck whose dedup hash already exists in the output directory is skipped.
The commander is the .cod `side` zone (Cockatrice's commander zone); it is also written as a card line.
"""
import argparse
import hashlib
import os
import re
import sys
import unicodedata
import xml.etree.ElementTree as ET


def fold(name):
    """Normalize a card name for hashing: no accents, plain quotes, ' // ' spacing, lower case."""
    s = "".join(c for c in unicodedata.normalize("NFD", name) if unicodedata.category(c) != "Mn")
    s = s.replace("\u2019", "'").replace("\u2018", "'").replace("\u201c", '"').replace("\u201d", '"')
    s = re.sub(r"\s*//\s*", " // ", s)
    return re.sub(r"\s+", " ", s).strip().lower()


def slugify(name):
    s = fold(name).replace("'", "")
    return re.sub(r"[^a-z0-9]+", "-", s).strip("-") or "deck"


def deck_hash(commanders, cards):
    """Hash of normalized commander set + card multiset. `cards` maps name -> count."""
    multiset = {}
    for n, c in cards.items():
        multiset[fold(n)] = multiset.get(fold(n), 0) + c
    body = "commander:" + "|".join(sorted(fold(c) for c in commanders)) + "\n"
    body += "\n".join("%d %s" % (multiset[k], k) for k in sorted(multiset))
    return hashlib.sha256(body.encode("utf-8")).hexdigest()


def parse_txt(text):
    """Parse the priority-deck format. Returns (headers dict, cards dict name -> count)."""
    headers, cards = {}, {}
    for raw in text.splitlines():
        line = raw.strip()
        if not line:
            continue
        if line.startswith("#"):
            m = re.match(r"#\s*(\w+)\s*:\s*(.*)$", line)
            if m:
                headers[m.group(1).lower()] = m.group(2).strip()
            continue
        m = re.match(r"(\d+)\s*x?\s+(.+)$", line)
        if m:
            cards[m.group(2).strip()] = cards.get(m.group(2).strip(), 0) + int(m.group(1))
    return headers, cards


def commanders_of(headers):
    return [c.strip() for c in re.split(r"\s+[/+]\s+", headers.get("commander", "")) if c.strip()]


def read_cod(path):
    root = ET.parse(path).getroot()
    name = (root.findtext("deckname") or os.path.splitext(os.path.basename(path))[0]).strip()
    main, side = {}, {}
    for z in root.findall("zone"):
        target = side if z.get("name") == "side" else main
        for c in z.findall("card"):
            target[c.get("name")] = target.get(c.get("name"), 0) + int(c.get("number", "1"))
    return name, main, side


def render(name, commanders, cards, url=None, submitted_by=None, issue=None):
    out = ["# name: " + name, "# commander: " + " / ".join(commanders)]
    if url:
        out.append("# url: " + url)
    if submitted_by:
        out.append("# submitted_by: " + submitted_by)
    if issue:
        out.append("# issue: " + issue)
    for n in sorted(cards, key=lambda k: (k not in commanders, k)):
        out.append("%d %s" % (cards[n], n))
    return "\n".join(out) + "\n"


def existing_hashes(outdir):
    found = {}
    if os.path.isdir(outdir):
        for fn in os.listdir(outdir):
            if fn.endswith(".txt"):
                with open(os.path.join(outdir, fn), encoding="utf-8") as f:
                    h, c = parse_txt(f.read())
                found[deck_hash(commanders_of(h), c)] = fn
    return found


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("files", nargs="+")
    ap.add_argument("-o", "--out", default="docs/priority-decks")
    ap.add_argument("--url")
    ap.add_argument("--submitted-by")
    ap.add_argument("--issue")
    ap.add_argument("--hash", action="store_true", help="print the dedup hash of each .txt file and exit")
    a = ap.parse_args()
    if a.hash:
        for p in a.files:
            h, c = parse_txt(open(p, encoding="utf-8").read())
            print(deck_hash(commanders_of(h), c), p)
        return 0
    seen = existing_hashes(a.out)
    os.makedirs(a.out, exist_ok=True)
    for p in a.files:
        name, cards, side = read_cod(p)
        commanders = sorted(side)
        for n, c in side.items():
            cards[n] = cards.get(n, 0) + c
        h = deck_hash(commanders, cards)
        if h in seen:
            print("skip %s: duplicate of %s" % (p, seen[h]))
            continue
        slug = slugify(os.path.splitext(os.path.basename(p))[0])
        dest = os.path.join(a.out, slug + ".txt")
        with open(dest, "w", encoding="utf-8", newline="\n") as f:
            f.write(render(name, commanders, cards, a.url, a.submitted_by, a.issue))
        seen[h] = slug + ".txt"
        print("wrote", dest)
    return 0


if __name__ == "__main__":
    sys.exit(main())
