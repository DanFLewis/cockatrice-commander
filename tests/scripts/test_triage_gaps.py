import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "scripts"))
import triage_gaps as tg  # noqa: E402


def write_game(d, gid, gaps, **extra):
    rep = {"version": 1, "game_key": gid, "gaps": [{"code": c, "card": k, "count": 1} for c, k in gaps]}
    rep.update(extra)
    with open(os.path.join(d, gid + ".json"), "w", encoding="utf-8") as f:
        json.dump(rep, f)


class FakeGh:
    """Mocked gh: records calls, serves a canned issue list."""

    def __init__(self, issues=()):
        self.issues = list(issues)
        self.calls = []
        self.next = 100

    def __call__(self, args):
        self.calls.append(args)
        if args[:2] == ["issue", "list"]:
            return json.dumps(self.issues)
        if args[:2] == ["issue", "create"]:
            self.next += 1
            return "https://github.com/x/y/issues/%d\n" % self.next
        return ""

    def of(self, verb):
        return [c for c in self.calls if c[:2] == ["issue", verb]]


class Base(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.d = self.tmp.name
        self.gaps = os.path.join(self.d, "gaps")
        os.makedirs(self.gaps)
        self.plan = os.path.join(self.d, "plan.md")
        self.audit = os.path.join(self.d, "audit.md")
        open(self.plan, "w").write("Planned: `api:Phases`\n")
        open(self.audit, "w").write("| 1 | `expr:Draw.NumCards` |\n")
        self.args = ["--gaps", self.gaps, "--plan", self.plan, "--audit", self.audit,
                     "--out", os.path.join(self.d, "t.md"), "--state-file", os.path.join(self.d, "s.json")]

    def tearDown(self):
        self.tmp.cleanup()

    def run_main(self, gh, *extra):
        return tg.main(self.args + list(extra), gh)

    def many(self, code, card, n, prefix="g"):
        for i in range(n):
            write_game(self.gaps, "%s%s%d" % (prefix, code[-3:], i), [(code, card)])


class Grouping(Base):
    def test_groups_count_games_decks_players(self):
        write_game(self.gaps, "a", [("x:1", "Foo"), ("x:1", "Foo")], deck_key="d1", players=["Ann", "Bob"])
        write_game(self.gaps, "b", [("x:1", "Foo"), ("x:2", "Foo")], deck_key="d2", players=["Ann"])
        g = tg.load_groups(self.gaps)
        self.assertEqual(set(g), {("x:1", "Foo"), ("x:2", "Foo")})
        foo = g[("x:1", "Foo")]
        self.assertEqual((len(foo["games"]), len(foo["decks"]), len(foo["players"])), (2, 2, 2))
        self.assertEqual(len(g[("x:2", "Foo")]["games"]), 1)

    def test_per_entry_deck_and_player_keys(self):
        rep = {"version": 1, "game_key": "k1", "players": 3, "gaps": [
            {"code": "x:1", "card": "Foo", "count": 2, "deck_key": "dA", "player_key": "pA"},
            {"code": "x:1", "card": "Foo", "count": 1, "deck_key": "dB", "player_key": "pA"},
            {"code": "x:1", "card": "Foo", "count": 1, "deck_key": "", "player_key": ""}]}
        with open(os.path.join(self.gaps, "k1.json"), "w", encoding="utf-8") as f:
            json.dump(rep, f)
        foo = tg.load_groups(self.gaps)[("x:1", "Foo")]
        self.assertEqual((len(foo["decks"]), len(foo["players"]), foo["count"]), (2, 1, 4))

    def test_no_player_names_in_output(self):
        write_game(self.gaps, "a", [("x:1", "Foo")], players=["Zorblax"])
        gh = FakeGh()
        self.run_main(gh)
        self.assertNotIn("Zorblax", open(self.args[self.args.index("--out") + 1]).read())


class ExportFile(Base):
    """The web page offers a JSON array of payload objects as a download; --gaps accepts it like a folder."""

    def write_export(self, items, name="export.json"):
        path = os.path.join(self.d, name)
        with open(path, "w", encoding="utf-8") as f:
            json.dump(items, f)
        return path

    def payload(self, gid, gaps, **extra):
        rep = {"id": gid, "kind": "gap_report", "submitter": "server", "game_key": gid,
               "gaps": [{"code": c, "card": k, "count": 1} for c, k in gaps]}
        rep.update(extra)
        return rep

    def test_export_array_groups_like_a_folder(self):
        path = self.write_export([self.payload("g1", [("x:1", "Foo")]), self.payload("g2", [("x:1", "Foo"), ("x:2", "Bar")]),
                                  {"id": "issue-1", "kind": "issue_report", "title": "t", "body": "b"}])
        g = tg.load_groups(path)
        self.assertEqual(set(g), {("x:1", "Foo"), ("x:2", "Bar")})
        self.assertEqual(len(g[("x:1", "Foo")]["games"]), 2)

    def test_export_item_without_game_key_uses_its_id(self):
        rep = self.payload("gap-1", [("x:1", "Foo")])
        del rep["game_key"]
        g = tg.load_groups(self.write_export([rep]))
        self.assertEqual(g[("x:1", "Foo")]["games"], {"gap-1"})

    def test_bad_or_missing_export_is_empty(self):
        bad = os.path.join(self.d, "bad.json")
        open(bad, "w").write("{not json")
        self.assertEqual(tg.load_groups(bad), {})
        self.assertEqual(tg.load_groups(os.path.join(self.d, "nope.json")), {})
        self.assertEqual(tg.load_groups(self.write_export({"unexpected": 1}, "obj.json")), {})

    def test_main_reads_an_export_file(self):
        path = self.write_export([self.payload("g%d" % i, [("new:thing", "C")]) for i in range(4)])
        args = ["--gaps", path] + self.args[2:]
        gh = FakeGh()
        self.assertEqual(tg.main(args + ["--file"], gh), 0)
        self.assertEqual(len(gh.of("create")), 1)

    def test_gaps_dir_alias_still_works(self):
        write_game(self.gaps, "a", [("x:1", "Foo")])
        self.assertEqual(len(tg.load_groups(self.gaps)), 1)
        args = ["--gaps-dir", self.gaps] + self.args[2:]
        self.assertEqual(tg.main(args, FakeGh()), 0)


class Classify(Base):
    def test_three_classes(self):
        write_game(self.gaps, "a", [("api:Phases", "A"), ("expr:Draw.NumCards", "B"), ("new:thing", "C"), ("exist:thing", "D")])
        gh = FakeGh([{"number": 7, "title": "exist:thing broken", "body": "", "state": "CLOSED"}])
        self.run_main(gh)
        res = {r["code"]: r for r in tg.classify(tg.load_groups(self.gaps), "api:Phases", "expr:Draw.NumCards",
                                                 gh.issues, {})}
        self.assertEqual(res["api:Phases"]["class"], "covered-by-plan")
        self.assertEqual(res["expr:Draw.NumCards"]["class"], "covered-by-plan")
        self.assertEqual(res["new:thing"]["class"], "new")
        self.assertEqual((res["exist:thing"]["class"], res["exist:thing"]["issue"]), ("existing-issue", 7))

    def test_report_written_and_dry_run_files_nothing(self):
        self.many("new:thing", "C", 5)
        gh = FakeGh()
        self.assertEqual(self.run_main(gh), 0)
        self.assertIn("## new (1)", open(self.args[self.args.index("--out") + 1]).read())
        self.assertEqual(gh.of("create") + gh.of("comment"), [])
        self.assertFalse(os.path.exists(os.path.join(self.d, "s.json")))

    def test_gh_queries_use_labels_and_code_search(self):
        self.many("new:thing", "C", 1)
        gh = FakeGh()
        self.run_main(gh)
        flat = [" ".join(c) for c in gh.calls]
        self.assertTrue(any("--label gap-report" in c for c in flat))
        self.assertTrue(any("new:thing in:title,body" in c for c in flat))
        self.assertTrue(all("--state all" in c for c in flat))


class Filing(Base):
    def test_threshold(self):
        self.many("new:big", "C", 3)
        self.many("new:small", "D", 2)
        gh = FakeGh()
        self.run_main(gh, "--file")
        creates = gh.of("create")
        self.assertEqual(len(creates), 1)
        c = creates[0]
        self.assertIn("Unautomated: new:big (3 games)", c)
        self.assertEqual([c[i + 1] for i, x in enumerate(c) if x == "--label"], ["gap-report", "needs-triage"])
        body = c[c.index("--body") + 1]
        self.assertIn("<!-- gap-key: new:big|C -->", body)

    def test_min_games_option(self):
        self.many("new:small", "D", 2)
        gh = FakeGh()
        self.run_main(gh, "--file", "--min-games", "2")
        self.assertEqual(len(gh.of("create")), 1)

    def test_dedupe_by_marker_and_state(self):
        self.many("new:big", "C", 4)
        marked = {"number": 9, "title": "t", "body": "x\n" + tg.marker("new:big", "C"), "state": "OPEN"}
        gh = FakeGh([marked])
        self.run_main(gh, "--file")
        self.assertEqual(gh.of("create"), [])
        # second run with no issues visible still does not refile: state remembers it
        gh2 = FakeGh()
        self.many("new:other", "E", 4)
        self.run_main(gh2, "--file")
        self.assertEqual(len(gh2.of("create")), 1)
        gh3 = FakeGh()
        self.run_main(gh3, "--file")
        self.assertEqual(gh3.of("create"), [])

    def test_comment_only_when_grown(self):
        self.many("exist:thing", "D", 3)
        issue = {"number": 7, "title": "exist:thing", "body": "", "state": "OPEN"}
        gh = FakeGh([issue])
        self.run_main(gh, "--file")
        self.assertEqual(len(gh.of("comment")), 1)  # first time: nothing recorded yet
        gh = FakeGh([issue])
        self.run_main(gh, "--file")
        self.assertEqual(gh.of("comment"), [])  # unchanged
        self.many("exist:thing", "D", 5, prefix="h")  # 8 distinct games now
        gh = FakeGh([issue])
        self.run_main(gh, "--file")
        self.assertEqual(len(gh.of("comment")), 1)
        self.assertEqual(gh.of("comment")[0][2], "7")
        self.assertEqual(json.load(open(os.path.join(self.d, "s.json")))["exist:thing|D"]["games"], 8)

    def test_body_has_no_player_names(self):
        write_game(self.gaps, "a", [("new:x", "C")], players=["Zorblax"])
        self.many("new:x", "C", 3, prefix="p")
        gh = FakeGh()
        self.run_main(gh, "--file")
        self.assertNotIn("Zorblax", json.dumps(gh.calls))


if __name__ == "__main__":
    unittest.main()
