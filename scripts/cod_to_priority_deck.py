#!/usr/bin/env python3
"""Convert Cockatrice .cod decks (or a plain `N Card Name` list) to docs/priority-decks/<slug>.txt.

Usage:
  cod_to_priority_deck.py DECK.cod [DECK2.cod ...] [-o DIR] [--url URL] [--submitted-by @user] [--issue REPO#N] [--seed]
  cod_to_priority_deck.py --hash FILE.txt ...

Stdlib only. A deck whose dedup hash already exists in the output directory is skipped.
Commander detection: the .cod `side` zone holds the commander but some decks also keep sideboard / maybe-board cards
there, so it is not taken wholesale.
  1. The deck's <bannerCard>, if it is in the side zone, is the commander. One more side card is added only if it
     pairs legally with it (Partner, Partner with X, Friends forever and other Partner variants, Choose a Background,
     Doctor's companion).
  2. Otherwise the side cards that are legal commanders (legendary creature, or text saying it can be your commander)
     are used, with the same pairing rule.
  3. If neither settles it, a warning is printed and the `# commander:` header is left empty for manual fixing.
Card facts come from the Forge cardsfolder (env FORGE_CARDSFOLDER or --cardsfolder). Side cards that are not
commanders are dropped: a sideboard card is not in the deck.
Decks are submissions by default; `--seed` writes `# tier: seed` (the maintainer's own decks, ranked below submissions).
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
    banner = (root.findtext("bannerCard") or "").strip()
    for z in root.findall("zone"):
        target = side if z.get("name") == "side" else main
        for c in z.findall("card"):
            target[c.get("name")] = target.get(c.get("name"), 0) + int(c.get("number", "1"))
    return name, main, side, banner


def forge_path(folder, name):
    """Path of a card script in a Forge cardsfolder (front face name; Forge drops punctuation, maps spaces to _)."""
    front = name.split("//")[0].strip().lower()
    base = re.sub(r"[^a-z0-9_]", "", front.replace(" ", "_").replace("-", "_"))
    return os.path.join(folder, base[:1], base + ".txt")


def card_info(folder, name):
    """Facts about a card from its Forge script, or None if it cannot be found.

    Keys: legal (can be a commander), partner ('generic', a variant like 'Friends forever', or None),
    partner_with (folded names), background (is one), choose_background, doctor, companion (Doctor's companion).
    """
    if not folder:
        return None
    try:
        with open(forge_path(folder, name), encoding="utf-8") as f:
            text = f.read()
    except OSError:
        return None
    face = re.split(r"(?m)^ALTERNATE\s*$", text)[0]
    types = re.search(r"(?m)^Types:(.*)$", face)
    types = types.group(1) if types else ""
    info = {"legal": ("Legendary" in types and "Creature" in types) or "can be your commander" in face,
            "partner": None, "partner_with": [], "background": "Background" in types,
            "choose_background": False, "doctor": "Time Lord Doctor" in types, "companion": False}
    for k in re.findall(r"(?m)^K:(.*)$", face):
        if k == "Partner":
            info["partner"] = "generic"
        elif k.startswith("Partner with:"):
            info["partner_with"].append(fold(k.split(":")[1]))
        elif k.startswith("Partner:"):
            info["partner"] = k.split(":", 1)[1]
        elif k == "Choose a Background":
            info["choose_background"] = True
        elif k == "Doctor's companion":
            info["companion"] = True
    return info


def pairs(a, b, ia, ib):
    """Can cards a and b be commanders together? ia / ib are card_info dicts (None = unknown = no)."""
    if not ia or not ib:
        return False
    if ia["partner"] and ia["partner"] == ib["partner"]:
        return True
    if fold(b) in ia["partner_with"] or fold(a) in ib["partner_with"]:
        return True
    if (ia["choose_background"] and ib["background"]) or (ib["choose_background"] and ia["background"]):
        return True
    return (ia["companion"] and ib["doctor"]) or (ib["companion"] and ia["doctor"])


def pick_commanders(side, banner, info_of):
    """Returns (commanders, warning). `info_of(name)` -> card_info dict or None. Empty list = undecided."""
    side = list(side)
    banner = next((n for n in side if banner and fold(n) == fold(banner)), None)
    if banner:
        mates = [n for n in side if n != banner and pairs(banner, n, info_of(banner), info_of(n))]
        if len(mates) > 1:
            return [banner], "banner card %s pairs with several side cards (%s); took the banner alone" % (
                banner, ", ".join(mates))
        return [banner] + mates, None
    legal = [n for n in side if (info_of(n) or {}).get("legal")]
    if len(legal) == 1:
        return legal, None
    if len(legal) == 2 and pairs(legal[0], legal[1], info_of(legal[0]), info_of(legal[1])):
        return legal, None
    if len(side) == 1:
        return side, None  # a lone side card is the commander even if the card script is unavailable
    return [], "cannot tell the commander from %d side cards (no banner card in the side zone, %d legal)" % (
        len(side), len(legal))


def render(name, commanders, cards, url=None, submitted_by=None, issue=None, seed=False):
    out = ["# name: " + name, "# commander: " + " / ".join(commanders)]
    if seed:
        out.append("# tier: seed")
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
    ap.add_argument("--seed", action="store_true", help="write `# tier: seed` (default: a submission, no tier header)")
    ap.add_argument("--cardsfolder", default=os.environ.get("FORGE_CARDSFOLDER", ""))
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
        name, cards, side, banner = read_cod(p)
        commanders, warning = pick_commanders(sorted(side), banner, lambda n: card_info(a.cardsfolder, n))
        if warning:
            print("WARNING %s: %s" % (p, warning), file=sys.stderr)
        if commanders:
            for n in commanders:
                cards[n] = cards.get(n, 0) + side[n]
        else:
            for n, c in side.items():  # undecided: keep everything for the manual fix
                cards[n] = cards.get(n, 0) + c
        h = deck_hash(commanders, cards)
        if h in seen:
            print("skip %s: duplicate of %s" % (p, seen[h]))
            continue
        slug = slugify(os.path.splitext(os.path.basename(p))[0])
        dest = os.path.join(a.out, slug + ".txt")
        with open(dest, "w", encoding="utf-8", newline="\n") as f:
            f.write(render(name, commanders, cards, a.url, a.submitted_by, a.issue, a.seed))
        seen[h] = slug + ".txt"
        print("wrote", dest)
    return 0


if __name__ == "__main__":
    sys.exit(main())
