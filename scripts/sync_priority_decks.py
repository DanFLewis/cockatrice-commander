#!/usr/bin/env python3
"""Sync open `deck-priority` GitHub issues into docs/priority-decks/*.txt.

Stdlib + the `gh` CLI only. Default is a dry run (prints what would be written
and which comments would be posted). `--apply` writes files; `--comment` posts
comments and closes processed issues (never implied by anything else).

Deck file format (shared with deck_audit_driver):
    # name: ...  /  # commander: ...  /  # url: ...  /  # submitted_by: ...
    # issue: owner/repo#N  /  # votes: N (added by this script on duplicates)
    N Card Name
"""
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import urllib.request

REPO = "DanFLewis/cockatrice-commander"
LABEL = "deck-priority"
DEFAULT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "priority-decks")

FORM_FIELDS = {
    "deck name": "name",
    "commander(s)": "commander",
    "commander": "commander",
    "deck url": "url",
    "decklist": "decklist",
}
HEADER_KEYS = ("name", "commander", "url", "submitted_by", "issue", "votes")
NO_RESPONSE = {"", "_no response_", "no response", "n/a", "none"}
CARD_RE = re.compile(r"^(\d+)\s*x?\s+(.+?)\s*$", re.IGNORECASE)
ARCHIDEKT_RE = re.compile(r"https?://(?:www\.)?archidekt\.com/decks/(\d+)", re.IGNORECASE)
URL_RE = re.compile(r"https?://[^\s)>\]]+")


def normalize_name(name):
    """Collapse whitespace, drop set codes / collector numbers / foil marks."""
    name = re.sub(r"\s*\([A-Za-z0-9]{2,6}\)(\s+[\w-]+)?\s*(\*[A-Za-z]\*)?\s*$", "", name)
    name = re.sub(r"\s*\*[A-Za-z]\*\s*$", "", name)
    name = name.replace("\u2019", "'")
    name = re.sub(r"\s*/+\s*", " // ", name) if "/" in name else name
    return re.sub(r"\s+", " ", name).strip()


def key(name):
    return normalize_name(name).casefold()


def parse_decklist(text):
    """Return list of (count, name). Stops at a Sideboard/Maybeboard section."""
    cards = {}
    order = []
    for raw in text.splitlines():
        line = raw.strip().strip("`")
        if not line or line.startswith((">", "#", "//", "```")):
            continue
        low = line.rstrip(":").casefold()
        if low in ("sideboard", "maybeboard", "sb", "considering"):
            break
        if line.endswith(":") or low in ("deck", "commander", "mainboard", "main"):
            continue
        if low.startswith("sb:"):
            continue
        m = CARD_RE.match(line)
        if not m:
            continue
        n, name = int(m.group(1)), normalize_name(m.group(2))
        if not name:
            continue
        k = name.casefold()
        if k not in cards:
            cards[k] = [name, 0]
            order.append(k)
        cards[k][1] += n
    return [(cards[k][1], cards[k][0]) for k in order]


def split_commanders(text):
    # " / " (single slash) separates partners in the S1 converter's deck files; "//" is a split or MDFC card.
    parts = re.split(r"\s*(?:\n|;|\+| & |(?<!/)\s/\s(?!/))\s*", text.strip())
    return [normalize_name(p) for p in parts if p.strip()]


def deck_hash(commanders, cards):
    cmd = sorted(key(c) for c in commanders)
    merged = {}
    for n, name in cards:
        merged[key(name)] = merged.get(key(name), 0) + n
    for c in commanders:  # the commander is part of the deck whether or not listed
        merged.setdefault(key(c), 1)
    payload = json.dumps([cmd, sorted(merged.items())], ensure_ascii=False)
    return hashlib.sha256(payload.encode("utf-8")).hexdigest()[:16]


def _clean(v):
    v = v.strip()
    return "" if v.casefold() in NO_RESPONSE else v


def parse_issue_body(body):
    """Parse an issue-form body or a webatrice header-comment body.

    Returns dict(name, commander, url, submitted_by, decklist) with '' for missing.
    """
    out = {"name": "", "commander": "", "url": "", "submitted_by": "", "decklist": ""}
    body = (body or "").replace("\r\n", "\n")
    # Issue form: "### Label\n\nvalue"
    sections = re.split(r"(?m)^###\s+(.+?)\s*$", body)
    if len(sections) > 1:
        for i in range(1, len(sections) - 1, 2):
            label = re.sub(r"\s*\(.*?\)\s*", "", sections[i]).strip().casefold()
            label = FORM_FIELDS.get(label) or FORM_FIELDS.get(sections[i].strip().casefold())
            if label:
                val = sections[i + 1].strip()
                val = re.sub(r"^```\w*\n?|\n?```$", "", val).strip()
                out[label] = _clean(val) if label != "decklist" else val
        if out["name"] or out["decklist"] or out["url"]:
            return out
    # Webatrice format: "# key: value" header comments then card lines.
    lines = []
    body = chr(10).join(l for l in body.splitlines() if not l.lstrip().startswith(">"))
    for line in body.splitlines():
        m = re.match(r"^\s*#\s*(\w+)\s*:\s*(.*?)\s*$", line)
        if m and m.group(1).lower() in HEADER_KEYS:
            k = m.group(1).lower()
            if k in out and not out[k]:
                out[k] = _clean(m.group(2))
        else:
            lines.append(line)
    out["decklist"] = "\n".join(lines)
    if not out["url"]:
        m = URL_RE.search(body)
        if m:
            out["url"] = m.group(0)
    return out


def archidekt_cards(data):
    """Extract (cards, commanders) from Archidekt deck JSON."""
    cards, cmds = [], []
    for entry in data.get("cards", []):
        cats = [c.casefold() for c in entry.get("categories") or []]
        if any(c in ("maybeboard", "sideboard") for c in cats):
            continue
        card = entry.get("card") or {}
        name = (card.get("oracleCard") or {}).get("name") or card.get("name")
        if not name:
            continue
        name = normalize_name(name)
        cards.append((int(entry.get("quantity", 1)), name))
        if "commander" in cats:
            cmds.append(name)
    return cards, cmds


def fetch_archidekt(deck_id):
    req = urllib.request.Request(
        "https://archidekt.com/api/decks/%s/" % deck_id,
        headers={"User-Agent": "cockatrice-priority-deck-sync", "Accept": "application/json"})
    with urllib.request.urlopen(req, timeout=30) as r:
        return json.load(r)


def slugify(text):
    s = re.sub(r"[^a-z0-9]+", "-", text.casefold()).strip("-")
    return (s or "deck")[:60].strip("-")


def read_deck_file(path):
    meta, cards = {}, []
    with open(path, encoding="utf-8") as f:
        text = f.read()
    for line in text.splitlines():
        m = re.match(r"^#\s*(\w+)\s*:\s*(.*)$", line)
        if m:
            meta.setdefault(m.group(1).lower(), []).append(m.group(2).strip())
    cards = parse_decklist(text)
    return meta, cards


def render_deck(name, commanders, url, submitted_by, issue_ref, votes, cards):
    lines = ["# name: %s" % name, "# commander: %s" % " + ".join(commanders)]
    if url:
        lines.append("# url: %s" % url)
    if submitted_by:
        lines.append("# submitted_by: %s" % submitted_by)
    lines.append("# issue: %s" % issue_ref)
    if votes > 1:
        lines.append("# votes: %d" % votes)
    have = {key(n) for _, n in cards}
    for c in commanders:
        if key(c) not in have:
            lines.append("1 %s" % c)
    lines += ["%d %s" % (n, nm) for n, nm in cards]
    return "\n".join(lines) + "\n"


def load_existing(out_dir):
    """hash -> (path, meta, cards)"""
    found = {}
    if not os.path.isdir(out_dir):
        return found
    for fn in sorted(os.listdir(out_dir)):
        if not fn.endswith(".txt"):
            continue
        p = os.path.join(out_dir, fn)
        meta, cards = read_deck_file(p)
        cmds = split_commanders((meta.get("commander") or [""])[0])
        found[deck_hash(cmds, cards)] = (p, meta, cards)
    return found


def process_issue(issue, out_dir, existing, fetcher=fetch_archidekt, repo=REPO):
    """Return dict(action, path, text, comment, close, reason). Mutates `existing`."""
    num = issue["number"]
    ref = "%s#%d" % (repo, num)
    p = parse_issue_body(issue.get("body", ""))
    name = p["name"] or issue.get("title", "").replace("[Priority Deck]", "").strip() or "Deck %d" % num
    author = (issue.get("author") or {}).get("login", "")
    submitted_by = p["submitted_by"] or ("@%s" % author if author else "")
    cards = parse_decklist(p["decklist"]) if p["decklist"] else []
    commanders = split_commanders(p["commander"]) if p["commander"] else []
    url = p["url"]
    if not cards and url:
        m = ARCHIDEKT_RE.search(url)
        if m:
            try:
                cards, acmds = archidekt_cards(fetcher(m.group(1)))
                commanders = commanders or acmds
            except Exception as e:  # network / HTTP / JSON
                return {"action": "skip", "reason": "Archidekt fetch failed: %s" % e, "comment": None, "close": False}
        else:
            return {"action": "need-list", "comment": (
                "Thanks for the submission! We can't fetch decks from that site automatically "
                "(many block scripted access). Could you paste the decklist as plain text "
                "(`1 Card Name` per line) into this issue, or use Submit for Rules Priority in "
                "Webatrice after importing the deck? We will pick it up on the next sync."),
                "close": False}
    if not cards:
        return {"action": "need-list", "comment": (
            "Thanks for the submission! No decklist was found in this issue. Please edit it "
            "to include the list as plain text (`1 Card Name` per line), or add an Archidekt link."),
            "close": False}
    if not commanders:
        return {"action": "skip", "reason": "no commander", "close": False, "comment": (
            "Thanks! Please tell us which card is the commander (add a `Commander(s)` value) "
            "so we can file this deck."), }
    h = deck_hash(commanders, cards)
    if h in existing:
        path, meta, ecards = existing[h]
        if ref in meta.get("issue", []):
            return {"action": "already", "path": path, "close": True,
                    "comment": None, "reason": "already recorded"}
        votes = int((meta.get("votes") or ["1"])[0] or 1) + 1
        text = open(path, encoding="utf-8").read()
        if re.search(r"(?m)^# votes:", text):
            text = re.sub(r"(?m)^# votes:.*$", "# votes: %d" % votes, text, count=1)
        else:
            text = re.sub(r"(?m)^(# issue:.*)$", r"\1\n# votes: %d" % votes, text, count=1)
        text = re.sub(r"(?m)^(# issue:.*)$", r"\1\n# issue: %s" % ref, text, count=1)
        meta.setdefault("issue", []).append(ref)
        meta["votes"] = [str(votes)]
        return {"action": "vote", "path": path, "text": text, "close": True,
                "comment": "This deck is already in `docs/priority-decks/`; counted as a vote (now %d). Thanks!" % votes}
    base = slugify(name)
    slug, i = base, 2
    while os.path.exists(os.path.join(out_dir, slug + ".txt")) or any(
            v[0] == os.path.join(out_dir, slug + ".txt") for v in existing.values()):
        slug = "%s-%d" % (base, i)
        i += 1
    path = os.path.join(out_dir, slug + ".txt")
    text = render_deck(name, commanders, url, submitted_by, ref, 1, cards)
    existing[h] = (path, {"issue": [ref]}, cards)
    return {"action": "add", "path": path, "text": text, "close": True,
            "comment": "Added to `docs/priority-decks/%s.txt` (%d cards). It now feeds the rules-implementation "
                       "priority audit. Thanks!" % (slug, sum(n for n, _ in cards))}


TITLE_PREFIX = "priority deck:"


def has_label(issue):
    return any((l.get("name") if isinstance(l, dict) else l) == LABEL for l in issue.get("labels") or [])


def is_candidate(issue):
    """Labeled, or titled "Priority deck: ..." (GitHub drops labels= for non-triagers)."""
    return has_label(issue) or issue.get("title", "").strip().casefold().startswith(TITLE_PREFIX)


def _gh_list(repo, *extra):
    out = subprocess.run(
        ["gh", "issue", "list", "-R", repo, "--state", "open", "--limit", "200",
         "--json", "number,title,body,author,url,labels", *extra],
        check=True, capture_output=True, text=True, encoding="utf-8").stdout
    return json.loads(out)


def gh_list_issues(repo):
    seen = {}
    for extra in (("--label", LABEL), ("--search", 'in:title "Priority deck:"')):
        for i in _gh_list(repo, *extra):
            if is_candidate(i):
                seen[i["number"]] = i
    return list(seen.values())


def gh_add_label(repo, num):
    subprocess.run(["gh", "issue", "edit", str(num), "-R", repo, "--add-label", LABEL], check=True)


def gh_comment(repo, num, body, close):
    subprocess.run(["gh", "issue", "comment", str(num), "-R", repo, "--body", body], check=True)
    if close:
        subprocess.run(["gh", "issue", "close", str(num), "-R", repo, "--reason", "completed"], check=True)


def main(argv=None, issues=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--repo", default=REPO)
    ap.add_argument("--out-dir", default=DEFAULT_DIR)
    ap.add_argument("--apply", action="store_true", help="write deck files (default: dry run)")
    ap.add_argument("--comment", action="store_true",
                    help="post comments and close processed issues (never default)")
    ap.add_argument("--audit-driver", help="path to deck_audit_driver; run after --apply")
    ap.add_argument("--audit-args", nargs=argparse.REMAINDER, default=[],
                    help="extra args for the audit driver (must be last)")
    a = ap.parse_args(argv)
    out_dir = os.path.normpath(a.out_dir)
    issues = gh_list_issues(a.repo) if issues is None else issues
    existing = load_existing(out_dir)
    wrote = 0
    for issue in sorted(issues, key=lambda i: i["number"]):
        r = process_issue(issue, out_dir, existing, repo=a.repo)
        if not has_label(issue):
            if a.comment:
                gh_add_label(a.repo, issue["number"])
                print("  added label %s" % LABEL)
            else:
                print("  would add label %s to #%d" % (LABEL, issue["number"]))
        print("#%d [%s] %s" % (issue["number"], r["action"], r.get("path") or r.get("reason", "")))
        if r.get("text"):
            if a.apply:
                os.makedirs(out_dir, exist_ok=True)
                with open(r["path"], "w", encoding="utf-8", newline="\n") as f:
                    f.write(r["text"])
                wrote += 1
            else:
                print("  would write %s:" % r["path"])
                print("\n".join("    " + l for l in r["text"].splitlines()[:8]) + "\n    ...")
        if r.get("comment"):
            if a.comment:
                gh_comment(a.repo, issue["number"], r["comment"], r["close"])
                print("  posted comment%s" % (" + closed" if r["close"] else ""))
            else:
                print("  would comment%s: %s" % (" + close" if r["close"] else "", r["comment"]))
        elif r["close"] and a.comment:
            gh_comment(a.repo, issue["number"], "Already recorded in `docs/priority-decks/`.", True)
    if a.audit_driver:
        cmd = [a.audit_driver] + a.audit_args
        if a.apply:
            print("running audit driver: %s" % " ".join(cmd))
            subprocess.run(cmd, check=True)
        else:
            print("would run audit driver: %s" % " ".join(cmd))
    print("done: %d file(s) %s" % (wrote, "written" if a.apply else "would be written (dry run; use --apply)"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
