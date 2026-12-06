#!/usr/bin/env python3
"""Triage gap reports (a folder of <id>.json files or one JSON export file) against the plan, the deck audit and GitHub issues.

Input (--gaps): a folder of <id>.json gap files or a single JSON export file (an array of gap_report payload
objects, downloaded from the submissions web page); each is the server's GapReport JSON: game_key, gaps[{code, card, count, ...}].
Entries are grouped by (reason code, card). For each group the script counts games, decks and distinct players
(the server writes `deck_key` and `player_key` on every gap entry; older files may carry report-level
`deck_key`/`deck` and `players`/`player`/`submitter`, which still count. The report-level `players` integer is the
game's player count and is not a player list). Each group is classified:

  existing-issue   an open or closed issue carries the dedupe marker or mentions the reason code (number reported)
  covered-by-plan  the reason code appears in the wiki Plan or in deck-audit.md
  new              neither

Output is a markdown report (--out). Dry run by default; with --file it files issues for `new` groups with at least
--min-games games and comments on matching existing issues when the game count grew since the last comment
(state in --state-file). The dedupe key is "<reason code>|<card>" in a hidden HTML comment in the issue body, so a
group is never filed twice. Player names never go into an issue or the report.
"""
import argparse
import glob
import hashlib
import json
import os
import re
import subprocess
import sys

DEFAULT_PLAN = "C:/Users/Dan/projects/cockatrice-commander.wiki/Plan.md"
DEFAULT_AUDIT = "C:/Users/Dan/projects/cockatrice-plans/deck-audit.md"
LABELS = ["gap-report", "needs-triage"]
MARK_RE = re.compile(r"<!--\s*gap-key:\s*(.*?)\s*-->", re.S)


def dedupe_key(code, card):
    return "%s|%s" % (code, card)


def marker(code, card):
    return "<!-- gap-key: %s -->" % dedupe_key(code, card).replace("--", "- -")


def run_gh(args):
    """Runs gh and returns stdout; raises RuntimeError on failure. Tests replace this."""
    p = subprocess.run(["gh"] + args, capture_output=True, text=True, encoding="utf-8")
    if p.returncode != 0:
        raise RuntimeError("gh %s failed: %s" % (" ".join(args[:3]), p.stderr.strip()))
    return p.stdout


def _names(v):
    if v is None or v == "":
        return []
    return [str(x) for x in v] if isinstance(v, list) else [str(v)]


def _reports(source):
    """Yield (default_game_key, report_dict) from a directory of <id>.json files or a single JSON export file
    (an array of payload objects, as the submissions web page offers for download)."""
    if os.path.isdir(source):
        for path in sorted(glob.glob(os.path.join(source, "*.json"))):
            try:
                with open(path, encoding="utf-8") as f:
                    rep = json.load(f)
            except (OSError, ValueError):
                continue
            if isinstance(rep, dict):
                yield os.path.splitext(os.path.basename(path))[0], rep
        return
    try:
        with open(source, encoding="utf-8") as f:
            data = json.load(f)
    except (OSError, ValueError):
        return
    if isinstance(data, dict):  # a single payload, or {"items": [...]}
        data = data.get("items") if isinstance(data.get("items"), list) else [data]
    if not isinstance(data, list):
        return
    for i, rep in enumerate(data):
        if isinstance(rep, dict):
            yield str(rep.get("id") or "item-%d" % i), rep


def load_groups(source):
    """{(code, card): {games:set, decks:set, players:set, count:int}} from a directory of <id>.json gap reports or a
    single JSON export file (array of gap_report payloads). Items of other kinds in an export are skipped."""
    groups = {}
    for default_game, rep in _reports(source):
        if rep.get("kind") not in (None, "gap_report"):
            continue
        game = str(rep.get("game_key") or default_game)
        # Report-level keys (older files / other producers); the server writes `deck_key` and `player_key` per gap
        # entry and `players` as the game's player count (an integer, not a list of names).
        decks = _names(rep.get("deck_key") or rep.get("deck"))
        legacy = rep.get("players") if isinstance(rep.get("players"), (list, str)) else None
        players = _names(legacy or rep.get("player") or rep.get("submitter"))
        for g in rep.get("gaps") or []:
            code, card = g.get("code"), g.get("card")
            if not code:
                continue
            grp = groups.setdefault((code, card or ""), {"games": set(), "decks": set(), "players": set(), "count": 0})
            grp["games"].add(game)
            grp["decks"].update(decks + _names(g.get("deck_key")))
            grp["players"].update(hashlib.sha1(p.encode()).hexdigest() for p in players + _names(g.get("player_key")))
            grp["count"] += int(g.get("count") or 1)
    return groups


def read_text(path):
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            return f.read()
    except OSError:
        return ""


def fetch_issues(repo, codes, gh=None):
    """All issues (open and closed) that carry a gap-report label or match a reason code in a search."""
    gh = gh or run_gh
    base = ["issue", "list", "--state", "all", "--limit", "500", "--json", "number,title,body,state"]
    if repo:
        base += ["--repo", repo]
    seen = {}
    for extra in [["--label", l] for l in LABELS] + [["--search", "%s in:title,body" % c] for c in sorted(codes)]:
        for it in json.loads(gh(base + extra) or "[]"):
            seen[it["number"]] = it
    return list(seen.values())


def classify(groups, plan_text, audit_text, issues, state):
    """Returns a list of result dicts sorted by games desc."""
    by_marker = {}
    for it in issues:
        for m in MARK_RE.findall(it.get("body") or ""):
            by_marker.setdefault(m, it)
    out = []
    for (code, card), g in groups.items():
        key = dedupe_key(code, card)
        issue = by_marker.get(key.replace("--", "- -"))
        if issue is None and key in state and state[key].get("issue"):
            issue = {"number": state[key]["issue"], "state": "?"}
        if issue is None:
            for it in issues:
                if code in (it.get("title") or "") or code in (it.get("body") or ""):
                    issue = it
                    break
        in_plan, in_audit = code in plan_text, code in audit_text
        if issue is not None:
            cls = "existing-issue"
        elif in_plan or in_audit:
            cls = "covered-by-plan"
        else:
            cls = "new"
        out.append({"code": code, "card": card, "key": key, "games": len(g["games"]), "decks": len(g["decks"]),
                    "players": len(g["players"]), "count": g["count"], "game_ids": sorted(g["games"]),
                    "class": cls, "issue": issue["number"] if issue else None,
                    "in_plan": in_plan, "in_audit": in_audit})
    out.sort(key=lambda r: (-r["games"], r["code"], r["card"]))
    return out


def report_md(results, min_games):
    lines = ["# Gap triage", "", "Groups: %d. Threshold for filing: %d games." % (len(results), min_games), ""]
    for cls in ("new", "existing-issue", "covered-by-plan"):
        rows = [r for r in results if r["class"] == cls]
        lines += ["## %s (%d)" % (cls, len(rows)), ""]
        if not rows:
            lines += ["None.", ""]
            continue
        lines += ["| Reason | Card | Games | Decks | Players | Hits | Issue | Plan | Audit |", "|---|---|--:|--:|--:|--:|---|---|---|"]
        for r in rows:
            lines.append("| `%s` | %s | %d | %d | %d | %d | %s | %s | %s |" % (
                r["code"], r["card"] or "-", r["games"], r["decks"], r["players"], r["count"],
                ("#%d" % r["issue"]) if r["issue"] else "-", "yes" if r["in_plan"] else "-", "yes" if r["in_audit"] else "-"))
        lines.append("")
    return "\n".join(lines)


def issue_body(r, results):
    others = sorted({x["card"] for x in results if x["code"] == r["code"] and x["card"] and x["card"] != r["card"]})[:5]
    cards = ([r["card"]] if r["card"] else []) + others
    lines = ["Reported by the server's gap log after games: the rules engine could not automate this.", "",
             "- Reason: `%s`" % r["code"], "- Card: %s" % (r["card"] or "(none)"),
             "- Games: %d, decks: %d, distinct players: %d" % (r["games"], r["decks"], r["players"]), "",
             "Example cards: " + (", ".join(cards) if cards else "(none)"), "",
             "Game ids: " + ", ".join(r["game_ids"][:10]), "", marker(r["code"], r["card"])]
    return "\n".join(lines)


def file_all(results, state, repo, min_games, gh=None, out=print):
    """Files new groups and comments on grown existing ones. Mutates `state`; returns number of actions."""
    gh = gh or run_gh
    repo_args = ["--repo", repo] if repo else []
    n = 0
    for r in results:
        key = r["key"]
        if r["class"] == "new" and r["games"] >= min_games and not (key in state and state[key].get("issue")):
            args = ["issue", "create"] + repo_args + ["--title", "Unautomated: %s (%d games)" % (r["code"], r["games"]),
                                                       "--body", issue_body(r, results)]
            for l in LABELS:
                args += ["--label", l]
            url = gh(args).strip()
            m = re.search(r"/(\d+)\s*$", url)
            state[key] = {"issue": int(m.group(1)) if m else None, "games": r["games"]}
            out("filed %s -> %s" % (key, url))
            n += 1
        elif r["class"] == "existing-issue" and r["issue"]:
            last = state.get(key, {}).get("games")
            if last is None or r["games"] > last:
                body = "Gap log update: %d games now report `%s`%s (was %s)." % (
                    r["games"], r["code"], (" on " + r["card"]) if r["card"] else "", last if last is not None else "not recorded")
                gh(["issue", "comment", str(r["issue"])] + repo_args + ["--body", body])
                state[key] = {"issue": r["issue"], "games": r["games"]}
                out("commented #%d for %s" % (r["issue"], key))
                n += 1
    return n


def load_state(path):
    try:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def save_state(path, state):
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        json.dump(state, f, indent=2, sort_keys=True)
        f.write("\n")
    os.replace(tmp, path)


def main(argv=None, gh=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--gaps", "--gaps-dir", dest="gaps", default="gaps",
                    help="folder of <id>.json gap reports, or one JSON export file (array of payloads) (default: ./%(default)s)")
    ap.add_argument("--plan", default=DEFAULT_PLAN)
    ap.add_argument("--audit", default=DEFAULT_AUDIT)
    ap.add_argument("--repo", default="DanFLewis/cockatrice-commander")
    ap.add_argument("--out", default="triage.md")
    ap.add_argument("--state-file", default="triage-state.json")
    ap.add_argument("--min-games", type=int, default=3)
    ap.add_argument("--file", action="store_true", help="file issues and comment (default: dry run, report only)")
    a = ap.parse_args(argv)
    groups = load_groups(a.gaps)
    state = load_state(a.state_file)
    try:
        issues = fetch_issues(a.repo, {c for c, _ in groups}, gh)
    except (RuntimeError, ValueError) as e:
        print("could not list issues: %s" % e, file=sys.stderr)
        return 2
    results = classify(groups, read_text(a.plan), read_text(a.audit), issues, state)
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        f.write(report_md(results, a.min_games) + "\n")
    print("wrote %s (%d groups)" % (a.out, len(results)))
    if a.file:
        try:
            file_all(results, state, a.repo, a.min_games, gh)
        finally:
            save_state(a.state_file, state)
    return 0


if __name__ == "__main__":
    sys.exit(main())
