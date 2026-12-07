import io
import json
import os
import sys
import tempfile
import unittest
from argparse import Namespace
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "scripts"))
import pull_submissions as ps  # noqa: E402

SECRET = "hunter2-very-secret"


class FakeTransport:
    def __init__(self, items, fail_login=False):
        self.items = items
        self.acked = []
        self.fail_login = fail_login
        self.calls = []

    def connect(self):
        self.calls.append("connect")

    def login(self, user, password):
        self.calls.append("login")
        if self.fail_login:
            raise ps.PullError("login failed: RespWrongPassword %s" % password)

    def list_submissions(self):
        return self.items

    def ack(self, ids):
        self.acked.extend(ids)

    def close(self):
        pass


class FakeGh:
    def __init__(self, existing_bodies=(), labels=("player-report", "needs-triage"), fail_create_for=()):
        self.calls = []
        self.existing = list(existing_bodies)
        self.labels = list(labels)
        self.fail_for = fail_create_for

    def __call__(self, args, cwd=None):
        self.calls.append(args)
        if args[1:3] == ["label", "list"]:
            return 0, json.dumps([{"name": n} for n in self.labels]), ""
        if args[1:3] == ["label", "create"]:
            self.labels.append(args[3])
            return 0, "", ""
        if args[1:3] == ["issue", "list"]:
            return 0, json.dumps([{"number": 7, "body": b} for b in self.existing]), ""
        if args[1:3] == ["issue", "create"]:
            if any(f in args[args.index("--title") + 1] for f in self.fail_for):
                return 1, "", "boom"
            return 0, "https://github.com/x/y/issues/99\n", ""
        return 1, "", "unexpected"


class FakeGit:
    """Pretends to be git; records calls, fails a chosen subcommand."""

    def __init__(self, fail=None, dirty=False):
        self.calls = []
        self.fail = fail
        self.dirty = dirty

    def __call__(self, args, cwd=None):
        sub = args[3]
        self.calls.append(sub)
        if sub == self.fail:
            return 1, "", "denied"
        if sub == "status":
            return 0, " M x" if self.dirty else "", ""
        if sub == "rev-parse" and "--abbrev-ref" in args:
            return 0, "main\n", ""
        if sub == "rev-parse":
            return 1, "", ""
        return 0, "", ""


def issue_item(n, title="Crash on cast", body="It broke"):
    iid = "issue-20261206T120000Z-%08x" % n
    return {"id": iid, "kind": "issue_report", "created": 1, "submitter": "alice",
            "payload": {"id": iid, "title": title, "body": body, "game_id": 12, "client_version": "1.2",
                        "server_version": "3.4", "created": "2026-12-06T12:00:00Z", "submitter": "alice"}}


def deck_item(n, key="k1", cards="1 Sol Ring\n1 Brago, King Eternal"):
    iid = "deck-20261206T120000Z-%08x" % n
    return {"id": iid, "kind": "priority_deck", "created": 1, "submitter": "bob",
            "payload": {"id": iid, "deck_name": "Brago %d" % n, "commander": "Brago, King Eternal", "url": "",
                        "notes": "n", "decklist": cards, "deck_key": key, "submitter": "bob"}}


def gap_item(n, ok=True):
    iid = "gap-20261206T120000Z-%08x" % n
    return {"id": iid, "kind": "gap_report", "created": 1, "submitter": "server",
            "payload": {"id": iid, "kind": "gap_report", "version": 1, "game_key": "abc", "automation": True,
                        "gaps": [{"code": "expr:Draw.NumCards", "card": "Brago, King Eternal", "count": 2}]}
            if ok else None}


class PullTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.args = Namespace(user="admin", repo="o/r", repo_dir=self.tmp, git_remote="origin", base_ref=None,
                              dry_run=False, gaps_dir=os.path.join(self.tmp, "gaps"))
        self.lines = []
        self.env = mock.patch.dict(os.environ, {ps.PASSWORD_ENV: SECRET})
        self.env.start()
        self.addCleanup(self.env.stop)

    def go(self, items, gh=None, git=None, **kw):
        t = FakeTransport(items, **kw)
        gh = gh or FakeGh()
        git = git or FakeGit()
        rc = ps.run(self.args, t, gh=gh, git=git, out=self.lines.append)
        return rc, t, gh, git

    def test_issue_filed_with_labels_and_context(self):
        rc, t, gh, _ = self.go([issue_item(1)])
        self.assertEqual(rc, 0)
        create = [c for c in gh.calls if c[1:3] == ["issue", "create"]][0]
        self.assertEqual([create[i + 1] for i, a in enumerate(create) if a == "--label"],
                         ["player-report", "needs-triage"])
        body = create[create.index("--body") + 1]
        self.assertIn("submission-id: issue-20261206T120000Z-00000001", body)
        self.assertIn("game_id: 12", body)
        self.assertIn("```", body)
        self.assertEqual(t.acked, ["issue-20261206T120000Z-00000001"])

    def test_missing_labels_created(self):
        gh = FakeGh(labels=())
        self.go([issue_item(1)], gh=gh)
        self.assertEqual(sorted(gh.labels), ["needs-triage", "player-report"])

    def test_dedup_skips_but_acks(self):
        it = issue_item(2)
        gh = FakeGh(existing_bodies=["x\n```\nsubmission-id: %s\n```" % it["id"]])
        rc, t, gh, _ = self.go([it], gh=gh)
        self.assertEqual(rc, 0)
        self.assertFalse([c for c in gh.calls if c[1:3] == ["issue", "create"]])
        self.assertEqual(t.acked, [it["id"]])

    def test_dedup_ignores_other_ids(self):
        gh = FakeGh(existing_bodies=["submission-id: issue-other"])
        rc, t, gh, _ = self.go([issue_item(3)], gh=gh)
        self.assertTrue([c for c in gh.calls if c[1:3] == ["issue", "create"]])

    def test_ack_only_successes(self):
        good, bad = issue_item(1), issue_item(2, title="FAILME")
        rc, t, _, _ = self.go([good, bad], gh=FakeGh(fail_create_for=("FAILME",)))
        self.assertEqual(rc, 1)
        self.assertEqual(t.acked, [good["id"]])

    def test_deck_written_committed_pushed(self):
        d = deck_item(1)
        git = FakeGit()
        rc, t, _, git = self.go([d], git=git)
        self.assertEqual(rc, 0)
        path = os.path.join(self.tmp, "docs", "priority-decks", d["id"] + ".txt")
        text = open(path, encoding="utf-8").read()
        self.assertIn("# commander: Brago, King Eternal", text)
        self.assertIn("# deck_key: k1", text)
        self.assertIn("1 Sol Ring", text)
        for sub in ("fetch", "checkout", "add", "commit", "push"):
            self.assertIn(sub, git.calls)
        self.assertEqual(t.acked, [d["id"]])

    def test_deck_dedup_by_key_in_batch(self):
        a, b = deck_item(1, key="same"), deck_item(2, key="same", cards="1 Sol Ring\n1 Other")
        rc, t, _, _ = self.go([a, b])
        files = os.listdir(os.path.join(self.tmp, "docs", "priority-decks"))
        self.assertEqual(files, [a["id"] + ".txt"])
        self.assertEqual(sorted(t.acked), sorted([a["id"], b["id"]]))

    def test_push_failure_acks_no_decks(self):
        rc, t, _, _ = self.go([deck_item(1), issue_item(1)], git=FakeGit(fail="push"))
        self.assertEqual(rc, 1)
        self.assertEqual(t.acked, [issue_item(1)["id"]])

    def test_dirty_clone_refused(self):
        rc, t, _, _ = self.go([deck_item(1)], git=FakeGit(dirty=True))
        self.assertEqual(rc, 1)
        self.assertEqual(t.acked, [])

    def test_gap_reports_written_to_folder_and_acked_without_filing(self):
        rc, t, gh, git = self.go([gap_item(1), gap_item(2)])
        self.assertEqual(rc, 0)
        self.assertEqual(sorted(t.acked), ["gap-20261206T120000Z-00000001", "gap-20261206T120000Z-00000002"])
        path = os.path.join(self.args.gaps_dir, "gap-20261206T120000Z-00000001.json")
        with open(path, encoding="utf-8") as f:
            self.assertEqual(json.load(f)["gaps"][0]["code"], "expr:Draw.NumCards")
        self.assertEqual(gh.calls, [])  # no labels, no issues
        self.assertEqual(git.calls, [])
        self.assertEqual([n for n in os.listdir(self.args.gaps_dir) if n.endswith(".tmp")], [])

    def test_gap_write_failure_not_acked(self):
        open(self.args.gaps_dir, "w").close()  # a file where the folder should be
        rc, t, _, _ = self.go([gap_item(1)])
        self.assertEqual(rc, 1)
        self.assertEqual(t.acked, [])

    def test_gap_unreadable_payload_left_queued(self):
        rc, t, _, _ = self.go([gap_item(1, ok=False)])
        self.assertEqual(rc, 1)
        self.assertEqual(t.acked, [])

    def test_gap_with_unsafe_id_refused(self):
        it = gap_item(1)
        it["id"] = "../evil"
        rc, t, _, _ = self.go([it])
        self.assertEqual(rc, 1)
        self.assertEqual(t.acked, [])
        self.assertFalse(os.path.exists(os.path.join(self.args.gaps_dir, "..", "evil.json")))

    def test_gap_dry_run_writes_nothing(self):
        self.args.dry_run = True
        rc, t, _, _ = self.go([gap_item(1)])
        self.assertEqual(rc, 0)
        self.assertEqual(t.acked, [])
        self.assertFalse(os.path.exists(self.args.gaps_dir))

    def test_dry_run_changes_nothing(self):
        self.args.dry_run = True
        gh, git = FakeGh(labels=()), FakeGit()
        rc, t, gh, git = self.go([issue_item(1), deck_item(1)], gh=gh, git=git)
        self.assertEqual(rc, 0)
        self.assertEqual(t.acked, [])
        self.assertFalse([c for c in gh.calls if c[1:3] in (["issue", "create"], ["label", "create"])])
        self.assertEqual(git.calls, [])
        self.assertFalse(os.path.exists(os.path.join(self.tmp, "docs")))
        self.assertTrue(any("would file" in l for l in self.lines))

    def test_password_never_printed(self):
        rc, t, _, _ = self.go([], fail_login=True)
        self.assertEqual(rc, 2)
        self.assertNotIn(SECRET, "\n".join(self.lines))

    def test_missing_password(self):
        with mock.patch.dict(os.environ, {ps.PASSWORD_ENV: ""}):
            rc, t, _, _ = self.go([])
        self.assertEqual(rc, 2)
        self.assertEqual(t.calls, [])


if __name__ == "__main__":
    unittest.main()
