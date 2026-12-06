#!/usr/bin/env python3
"""Pull player submissions (issue reports, priority decks) from the game server's queue.

Run on the maintainer's own machine, logged in to the server as an admin account:

    set COCKATRICE_PASSWORD=...            (in your environment; never an argument or a file)
    python scripts/pull_submissions.py --url wss://HOST:4748 --user ADMIN --repo-dir C:/path/to/clone [--dry-run]

Issue reports become GitHub issues (`gh issue create`, labels player-report + needs-triage, body carries
`submission-id: <id>` so a rerun never files one twice). Priority decks are written as deck files to the
`priority-deck-submissions` branch of --repo-dir and pushed; scripts/sync_priority_decks.py --from-branch folds
them into docs/priority-decks/. Only items that were filed or written are acknowledged to the server.
--dry-run prints what would happen and acknowledges nothing. Exit code: 0 all fine, 1 an item failed,
2 could not connect/log in/list.

Needs: `pip install websockets grpcio-tools` (protoc for the Python bindings; the bindings are generated into a
temporary directory at run time from libcockatrice_protocol/.../pb/*.proto and never committed) and the `gh` and
`git` CLIs logged in.

Gap reports (the server's record of card effects it could not automate) are written to --gaps-dir (default ./gaps)
as <id>.json and acknowledged; no GitHub issue is filed for them.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sync_priority_decks as spd  # noqa: E402

REPO = "DanFLewis/cockatrice-commander"
BRANCH = "priority-deck-submissions"
PASSWORD_ENV = "COCKATRICE_PASSWORD"
LABELS = {
    "player-report": ("0e8a16", "Filed from an in-game report"),
    "needs-triage": ("fbca04", "Not looked at yet"),
}
KIND_NAMES = {0: "priority_deck", 1: "issue_report", 2: "gap_report"}  # Response_ListSubmissions.Kind
ID_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9_-]{0,99}$")
PROTO_REL = os.path.join("libcockatrice_protocol", "libcockatrice", "protocol", "pb")
REPO_ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
RESPONSE_TIMEOUT = 30


class PullError(Exception):
    pass


# ---------------------------------------------------------------- transport (server side)

def generate_bindings(proto_dir, out_dir):
    """Run protoc over every .proto in proto_dir into out_dir; returns out_dir."""
    proto_dir, out_dir = os.path.abspath(proto_dir), os.path.abspath(out_dir)
    protos = sorted(f for f in os.listdir(proto_dir) if f.endswith(".proto"))
    if not protos:
        raise PullError("no .proto files in %s" % proto_dir)
    try:
        import grpc_tools.protoc  # noqa: F401
        cmd = [sys.executable, "-m", "grpc_tools.protoc"]
    except ImportError:
        cmd = ["protoc"]
    cmd += ["-I", proto_dir, "--python_out=" + out_dir] + [os.path.join(proto_dir, f) for f in protos]
    try:
        r = subprocess.run(cmd, capture_output=True, text=True)
    except FileNotFoundError:
        raise PullError("protoc not found: `pip install grpcio-tools` (or put protoc on PATH)")
    if r.returncode != 0:
        raise PullError("protoc failed: %s" % r.stderr.strip()[:500])
    return out_dir


class WsTransport:
    """Websocket client for the Cockatrice protocol: binary frames, one ServerMessage / CommandContainer each."""

    def __init__(self, url, proto_dir, gen_dir=None):
        self.url = url
        self.proto_dir = proto_dir
        self.gen_dir = gen_dir
        self.ws = None
        self.next_id = 1

    def _load(self):
        gen = self.gen_dir or tempfile.mkdtemp(prefix="cockatrice-pb-")
        generate_bindings(self.proto_dir, gen)
        sys.path.insert(0, gen)
        import importlib
        names = ["commands_pb2", "session_commands_pb2", "admin_commands_pb2", "server_message_pb2",
                 "response_pb2", "command_list_submissions_pb2", "command_ack_submissions_pb2",
                 "response_list_submissions_pb2", "response_ack_submissions_pb2", "response_login_pb2"]
        self.pb = {n[:-4]: importlib.import_module(n) for n in names}

    def connect(self):
        try:
            from websockets.sync.client import connect
        except ImportError:
            raise PullError("missing dependency: pip install websockets")
        self._load()
        try:
            self.ws = connect(self.url, max_size=None, open_timeout=RESPONSE_TIMEOUT)
        except Exception as e:
            raise PullError("cannot connect to %s: %s" % (self.url, e))

    def _call(self, scope, ext, cmd):
        pb = self.pb
        cid = self.next_id
        self.next_id += 1
        cont = pb["commands"].CommandContainer()
        cont.cmd_id = cid
        getattr(cont, scope).add().Extensions[ext].CopyFrom(cmd)
        self.ws.send(cont.SerializeToString())
        while True:
            try:
                raw = self.ws.recv(timeout=RESPONSE_TIMEOUT)
            except TimeoutError:
                raise PullError("server did not answer in %ds" % RESPONSE_TIMEOUT)
            msg = pb["server_message"].ServerMessage()
            msg.ParseFromString(raw)
            if msg.message_type == msg.RESPONSE and msg.response.cmd_id == cid:
                return msg.response

    def login(self, user, password):
        pb = self.pb
        cmd = pb["session_commands"].Command_Login()
        cmd.user_name = user
        cmd.password = password
        cmd.clientid = "pull_submissions"
        cmd.clientver = "pull_submissions"
        cmd.clientfeatures.extend(["client_id", "client_ver", "websocket"])
        resp = self._call("session_command", pb["session_commands"].Command_Login.ext, cmd)
        if resp.response_code != resp.RespOk:
            name = resp.ResponseCode.Name(resp.response_code)
            hint = ""
            if name == "RespClientUpdateRequired":
                hint = " (server may require challenge-response login, which this script does not do)"
            raise PullError("login failed: %s%s" % (name, hint))

    def list_submissions(self):
        pb = self.pb
        cmd = pb["command_list_submissions"].Command_ListSubmissions()
        resp = self._call("admin_command", pb["command_list_submissions"].Command_ListSubmissions.ext, cmd)
        if resp.response_code != resp.RespOk:
            raise PullError("list submissions failed: %s (is %s an admin?)" % (
                resp.ResponseCode.Name(resp.response_code), "this account"))
        ext = resp.Extensions[pb["response_list_submissions"].Response_ListSubmissions.ext]
        items = []
        for it in ext.items:
            try:
                payload = json.loads(it.payload_json)
            except ValueError:
                payload = None
            items.append({"id": it.id, "kind": KIND_NAMES.get(it.kind, "unknown"),
                          "created": it.created, "submitter": it.submitter, "payload": payload})
        return items

    def ack(self, ids):
        pb = self.pb
        cmd = pb["command_ack_submissions"].Command_AckSubmissions()
        cmd.ids.extend(ids)
        resp = self._call("admin_command", pb["command_ack_submissions"].Command_AckSubmissions.ext, cmd)
        if resp.response_code != resp.RespOk:
            raise PullError("ack failed: %s" % resp.ResponseCode.Name(resp.response_code))

    def close(self):
        if self.ws is not None:
            try:
                self.ws.close()
            except Exception:
                pass


# ---------------------------------------------------------------- gh / git runners

def run_cmd(args, cwd=None):
    """Default command runner: (returncode, stdout, stderr)."""
    r = subprocess.run(args, capture_output=True, text=True, encoding="utf-8", cwd=cwd)
    return r.returncode, r.stdout, r.stderr


# ---------------------------------------------------------------- issue reports

def issue_body(item):
    p = item["payload"]
    ctx = ["submission-id: %s" % item["id"], "submitter: %s" % (p.get("submitter") or item.get("submitter", ""))]
    if p.get("game_id") is not None:
        ctx.append("game_id: %s" % p["game_id"])
    for k in ("client_version", "server_version", "created"):
        if p.get(k):
            ctx.append("%s: %s" % (k, p[k]))
    return "%s\n\n---\nFiled from an in-game report.\n\n```\n%s\n```\n" % (p["body"].rstrip(), "\n".join(ctx))


def ensure_labels(repo, gh, dry_run, out):
    rc, so, se = gh(["gh", "label", "list", "-R", repo, "--limit", "200", "--json", "name"])
    if rc != 0:
        raise PullError("gh label list failed: %s" % se.strip()[:300])
    have = {l["name"] for l in json.loads(so or "[]")}
    for name, (color, desc) in LABELS.items():
        if name in have:
            continue
        if dry_run:
            out("would create label %s" % name)
            continue
        rc, so, se = gh(["gh", "label", "create", name, "-R", repo, "--color", color, "--description", desc])
        if rc != 0:
            raise PullError("gh label create %s failed: %s" % (name, se.strip()[:300]))


def find_issue(repo, item_id, gh):
    rc, so, se = gh(["gh", "issue", "list", "-R", repo, "--state", "all", "--limit", "20",
                     "--search", '"submission-id: %s" in:body' % item_id, "--json", "number,body"])
    if rc != 0:
        raise PullError("gh issue search failed: %s" % se.strip()[:300])
    for i in json.loads(so or "[]"):
        if ("submission-id: %s" % item_id) in (i.get("body") or ""):
            return i["number"]
    return None


def file_issue(item, repo, gh, dry_run, out):
    p = item["payload"]
    title = re.sub(r"\s+", " ", p.get("title") or "").strip()[:120]
    if not title or not p.get("body"):
        raise PullError("issue report has no title or body")
    num = find_issue(repo, item["id"], gh)
    if num is not None:
        out("%s: already filed as #%s, skipping" % (item["id"], num))
        return "duplicate"
    if dry_run:
        out("%s: would file issue %r (labels %s)" % (item["id"], title, ", ".join(LABELS)))
        return "dry"
    args = ["gh", "issue", "create", "-R", repo, "--title", title, "--body", issue_body(item)]
    for l in LABELS:
        args += ["--label", l]
    rc, so, se = gh(args)
    if rc != 0:
        raise PullError("gh issue create failed: %s" % se.strip()[:300])
    out("%s: filed %s" % (item["id"], so.strip()))
    return "filed"


# ---------------------------------------------------------------- priority decks

def write_gap(item, gaps_dir, dry_run, out):
    """Writes one gap report to <gaps_dir>/<id>.json (temp file + replace). Rewriting the same id is harmless."""
    iid = item["id"]
    if not ID_RE.match(iid):
        raise PullError("unsafe id %r" % iid)
    path = os.path.join(gaps_dir, iid + ".json")
    if dry_run:
        out("%s: would write %s" % (iid, path))
        return "dry"
    os.makedirs(gaps_dir, exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        json.dump(item["payload"], f, indent=2, ensure_ascii=False)
        f.write("\n")
    os.replace(tmp, path)
    out("%s: wrote %s" % (iid, path))
    return "written"


def deck_text(item):
    p = item["payload"]
    lines = ["# name: %s" % p["deck_name"], "# commander: %s" % p["commander"]]
    if p.get("url"):
        lines.append("# url: %s" % p["url"])
    lines.append("# submitted_by: %s" % (p.get("submitter") or item.get("submitter", "")))
    if p.get("notes"):
        lines.append("# notes: %s" % re.sub(r"\s+", " ", p["notes"]).strip())
    lines.append("# submission: %s" % item["id"])
    if p.get("deck_key"):
        lines.append("# deck_key: %s" % p["deck_key"])
    lines += [l for l in p["decklist"].splitlines() if l.strip()]
    return "\n".join(lines) + "\n"


def existing_keys(out_dir):
    """submission ids and deck_keys already in the deck dir (on the checked-out submissions branch)."""
    ids, keys = set(), set()
    if os.path.isdir(out_dir):
        for fn in os.listdir(out_dir):
            if fn.endswith(".txt"):
                with open(os.path.join(out_dir, fn), encoding="utf-8") as f:
                    for line in f:
                        m = re.match(r"^#\s*(submission|deck_key)\s*:\s*(\S+)", line)
                        if m:
                            (ids if m.group(1) == "submission" else keys).add(m.group(2))
    return ids, keys


def write_decks(items, repo_dir, remote, base_ref, dry_run, git, out):
    """Write deck items to the submissions branch, commit, push. Returns {id: status or PullError}."""
    results = {}
    if not items:
        return results
    g = lambda *a: git(["git", "-C", repo_dir, *a])  # noqa: E731

    def must(*a):
        rc, so, se = g(*a)
        if rc != 0:
            raise PullError("git %s failed: %s" % (a[0], se.strip()[:300]))
        return so

    if dry_run:
        for it in items:
            out("%s: would write deck %r to branch %s" % (it["id"], it["payload"].get("deck_name"), BRANCH))
        return {it["id"]: "dry" for it in items}
    try:
        if must("status", "--porcelain").strip():
            raise PullError("%s has uncommitted changes; use a clean clone" % repo_dir)
        orig = must("rev-parse", "--abbrev-ref", "HEAD").strip()
        must("fetch", remote)
        rc, _, _ = g("rev-parse", "--verify", "-q", "%s/%s" % (remote, BRANCH))
        must("checkout", "-q", "-B", BRANCH, "%s/%s" % (remote, BRANCH) if rc == 0 else (base_ref or "%s/commander-rules" % remote))
    except PullError as e:
        return {it["id"]: e for it in items}
    out_dir = os.path.join(repo_dir, spd.DECKS_REL)
    os.makedirs(out_dir, exist_ok=True)
    seen_ids, seen_keys = existing_keys(out_dir)
    existing = spd.load_existing(out_dir)
    written = []
    for it in items:
        try:
            p = it["payload"]
            cards = spd.parse_decklist(p["decklist"])
            cmds = spd.split_commanders(p["commander"])
            if not cards or not cmds:
                raise PullError("deck has no cards or no commander")
            h = spd.deck_hash(cmds, cards)
            dk = p.get("deck_key")
            if it["id"] in seen_ids or (dk and dk in seen_keys) or h in existing:
                out("%s: deck already on %s, skipping" % (it["id"], BRANCH))
                results[it["id"]] = "duplicate"
                continue
            path = os.path.join(out_dir, "%s.txt" % it["id"])
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(deck_text(it))
            existing[h] = (path, {}, cards)
            seen_ids.add(it["id"])
            if dk:
                seen_keys.add(dk)
            written.append(it["id"])
            results[it["id"]] = "written"
            out("%s: wrote %s" % (it["id"], os.path.relpath(path, repo_dir)))
        except (PullError, OSError, KeyError) as e:
            results[it["id"]] = e if isinstance(e, PullError) else PullError("deck write failed: %r" % (e,))
    try:
        if written:
            must("add", spd.DECKS_REL)
            must("commit", "-q", "-m", "Add %d priority deck submission(s)" % len(written))
            must("push", "-q", remote, BRANCH)
            out("pushed %d deck(s) to %s/%s" % (len(written), remote, BRANCH))
    except PullError as e:
        for i in written:
            results[i] = e
    finally:
        g("checkout", "-q", orig)
    return results


# ---------------------------------------------------------------- main

def run(args, transport, gh=run_cmd, git=run_cmd, out=print):
    password = os.environ.get(PASSWORD_ENV, "")
    if not password:
        out("error: set %s in your environment" % PASSWORD_ENV)
        return 2
    try:
        transport.connect()
        transport.login(args.user, password)
        items = transport.list_submissions()
    except PullError as e:
        out("error: %s" % str(e).replace(password, "***"))
        transport.close()
        return 2
    out("%d pending item(s)%s" % (len(items), " (dry run)" if args.dry_run else ""))
    failures = 0
    ok_ids = []
    decks, issues, gaps = [], [], []
    for it in items:
        if not isinstance(it.get("payload"), dict):
            out("%s: unreadable payload, left in queue" % it["id"])
            failures += 1
        elif it["kind"] == "issue_report":
            issues.append(it)
        elif it["kind"] == "priority_deck":
            decks.append(it)
        elif it["kind"] == "gap_report":
            gaps.append(it)
    if issues:
        try:
            ensure_labels(args.repo, gh, args.dry_run, out)
        except PullError as e:
            out("error: %s" % e)
            failures += len(issues)
            issues = []
    for it in issues:
        try:
            if file_issue(it, args.repo, gh, args.dry_run, out) != "dry":
                ok_ids.append(it["id"])
        except (PullError, KeyError, ValueError) as e:
            out("%s: FAILED %s" % (it["id"], e))
            failures += 1
    for it in gaps:  # no issues are filed for these; a triage agent reads the folder later
        try:
            if write_gap(it, args.gaps_dir, args.dry_run, out) != "dry":
                ok_ids.append(it["id"])
        except (PullError, OSError, KeyError, ValueError) as e:
            out("%s: FAILED %s" % (it["id"], e))
            failures += 1
    for iid, res in write_decks(decks, args.repo_dir, args.git_remote, args.base_ref, args.dry_run, git, out).items():
        if isinstance(res, PullError):
            out("%s: FAILED %s" % (iid, res))
            failures += 1
        elif res != "dry":
            ok_ids.append(iid)
    if ok_ids and not args.dry_run:
        try:
            transport.ack(ok_ids)
            out("acknowledged %d item(s)" % len(ok_ids))
        except PullError as e:
            out("error: %s (items stay queued; a rerun skips them as duplicates)" % e)
            failures += 1
    elif args.dry_run:
        out("dry run: nothing acknowledged")
    transport.close()
    return 1 if failures else 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--url", required=True, help="websocket URL of the server, e.g. wss://host:4748 (ws:// for plain)")
    ap.add_argument("--user", required=True, help="admin account name (password comes from $%s)" % PASSWORD_ENV)
    ap.add_argument("--repo", default=REPO, help="GitHub repo for issues (default: %(default)s)")
    ap.add_argument("--repo-dir", default=REPO_ROOT, help="clean git clone to commit decks to (default: this checkout)")
    ap.add_argument("--git-remote", default="origin", help="remote of --repo-dir to push to (default: %(default)s)")
    ap.add_argument("--base-ref", help="ref to start the submissions branch from if it does not exist yet "
                                       "(default: <remote>/commander-rules)")
    ap.add_argument("--gaps-dir", default="gaps", help="folder for gap reports, one <id>.json each (default: ./%(default)s)")
    ap.add_argument("--proto-dir", default=os.path.join(REPO_ROOT, PROTO_REL), help="directory of the .proto files")
    ap.add_argument("--dry-run", action="store_true", help="print what would happen; file, write and ack nothing")
    a = ap.parse_args(argv)
    return run(a, WsTransport(a.url, a.proto_dir))


if __name__ == "__main__":
    sys.exit(main())
