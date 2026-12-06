import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "scripts"))
import sync_priority_decks as s  # noqa: E402

FORM = """### Deck Name

Brago Flicker

### Commander(s)

Brago, King Eternal

### Deck URL (optional)

_No response_

### Decklist (plain text `1 Card Name`, recommended)

1 Sol Ring
1 Panharmonicon
2x Island (M21) 270
Sideboard:
1 Ignored Card
"""

WEB = """# name: Webatrice Deck
# commander: Atraxa, Praetors' Voice
# url: https://moxfield.com/decks/abc
# submitted_by: @bob
1 Atraxa, Praetors' Voice
1 Sol Ring
"""


def issue(n, body, title="t"):
    return {"number": n, "title": title, "body": body, "author": {"login": "alice"}}


class ParserTests(unittest.TestCase):
    def test_form(self):
        p = s.parse_issue_body(FORM)
        self.assertEqual(p["name"], "Brago Flicker")
        self.assertEqual(p["commander"], "Brago, King Eternal")
        self.assertEqual(p["url"], "")
        self.assertIn("Sol Ring", p["decklist"])

    def test_webatrice(self):
        p = s.parse_issue_body(WEB)
        self.assertEqual(p["name"], "Webatrice Deck")
        self.assertEqual(p["submitted_by"], "@bob")
        self.assertEqual(p["url"], "https://moxfield.com/decks/abc")
        self.assertEqual(s.parse_decklist(p["decklist"])[0], (1, "Atraxa, Praetors' Voice"))

    def test_decklist(self):
        cards = s.parse_decklist(FORM.split("recommended)")[1])
        self.assertEqual(cards, [(1, "Sol Ring"), (1, "Panharmonicon"), (2, "Island")])

    def test_decklist_merges_duplicates(self):
        self.assertEqual(s.parse_decklist("1 Island\n3 island"), [(4, "Island")])

    def test_normalize(self):
        self.assertEqual(s.normalize_name("  Fire   //Ice "), "Fire // Ice")
        self.assertEqual(s.normalize_name("Sol Ring (C21) 263 *F*"), "Sol Ring")

    def test_hash_order_and_case_insensitive(self):
        a = s.deck_hash(["Brago"], [(1, "Sol Ring"), (2, "Island")])
        b = s.deck_hash(["brago"], [(2, "island"), (1, "SOL RING")])
        self.assertEqual(a, b)
        self.assertNotEqual(a, s.deck_hash(["Brago"], [(1, "Sol Ring")]))

    def test_archidekt(self):
        data = {"cards": [
            {"quantity": 1, "categories": ["Commander"], "card": {"oracleCard": {"name": "Brago, King Eternal"}}},
            {"quantity": 1, "categories": ["Ramp"], "card": {"oracleCard": {"name": "Sol Ring"}}},
            {"quantity": 1, "categories": ["Maybeboard"], "card": {"oracleCard": {"name": "Nope"}}}]}
        cards, cmds = s.archidekt_cards(data)
        self.assertEqual(cards, [(1, "Brago, King Eternal"), (1, "Sol Ring")])
        self.assertEqual(cmds, ["Brago, King Eternal"])


class ProcessTests(unittest.TestCase):
    def test_add_dedupe_vote(self):
        with tempfile.TemporaryDirectory() as d:
            ex = s.load_existing(d)
            r = s.process_issue(issue(1, FORM), d, ex)
            self.assertEqual(r["action"], "add")
            self.assertTrue(r["path"].endswith("brago-flicker.txt"))
            self.assertIn("# issue: %s#1" % s.REPO, r["text"])
            self.assertIn("1 Brago, King Eternal", r["text"])
            with open(r["path"], "w", encoding="utf-8") as f:
                f.write(r["text"])
            ex = s.load_existing(d)
            r2 = s.process_issue(issue(2, FORM.replace("Sol Ring", "sol ring")), d, ex)
            self.assertEqual(r2["action"], "vote")
            self.assertIn("# votes: 2", r2["text"])
            r3 = s.process_issue(issue(1, FORM), d, s.load_existing(d))
            self.assertEqual(r3["action"], "already")

    def test_moxfield_url_only_asks_for_list(self):
        body = "### Deck Name\n\nX\n\n### Commander(s)\n\nY\n\n### Deck URL (optional)\n\nhttps://moxfield.com/decks/q\n\n### Decklist\n\n_No response_\n"
        with tempfile.TemporaryDirectory() as d:
            r = s.process_issue(issue(3, body), d, {})
            self.assertEqual(r["action"], "need-list")
            self.assertIn("paste", r["comment"])
            self.assertFalse(r["close"])

    def test_archidekt_fallback(self):
        body = "### Deck Name\n\nX\n\n### Commander(s)\n\n_No response_\n\n### Deck URL (optional)\n\nhttps://archidekt.com/decks/123/foo\n\n### Decklist\n\n_No response_\n"
        data = {"cards": [{"quantity": 1, "categories": ["Commander"], "card": {"oracleCard": {"name": "Y"}}},
                          {"quantity": 1, "categories": [], "card": {"oracleCard": {"name": "Sol Ring"}}}]}
        seen = []
        with tempfile.TemporaryDirectory() as d:
            r = s.process_issue(issue(4, body), d, {}, fetcher=lambda i: seen.append(i) or data)
        self.assertEqual(seen, ["123"])
        self.assertEqual(r["action"], "add")
        self.assertIn("# commander: Y", r["text"])

    def test_dry_run_writes_nothing(self):
        with tempfile.TemporaryDirectory() as d:
            s.main(["--out-dir", d], issues=[issue(1, FORM)])
            self.assertEqual(os.listdir(d), [])
            s.main(["--out-dir", d, "--apply"], issues=[issue(1, FORM)])
            self.assertEqual(os.listdir(d), ["brago-flicker.txt"])


class WebatriceTests(unittest.TestCase):
    BODY = chr(10).join([
        "# name: Partners",
        "# commander: Thrasios, Triton Hero + Tymna the Weaver",
        "1 Thrasios, Triton Hero", "1 Tymna the Weaver", "1 Sol Ring", "",
        "> 1 Fake Card in notes", "> see https://example.com/notes"])

    def test_partners_and_blockquotes(self):
        p = s.parse_issue_body(self.BODY)
        self.assertEqual(s.split_commanders(p["commander"]),
                         ["Thrasios, Triton Hero", "Tymna the Weaver"])
        self.assertEqual(s.parse_decklist(p["decklist"]),
                         [(1, "Thrasios, Triton Hero"), (1, "Tymna the Weaver"), (1, "Sol Ring")])
        self.assertEqual(p["url"], "")

    def test_slash_partners_from_s1_files(self):
        self.assertEqual(s.split_commanders("Thrasios, Triton Hero / Tymna the Weaver"),
                         ["Thrasios, Triton Hero", "Tymna the Weaver"])
        self.assertEqual(s.split_commanders("Esika, God of the Tree // The Prismatic Bridge"),
                         ["Esika, God of the Tree // The Prismatic Bridge"])

    def test_s1_partner_file_dedupes(self):
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, "p.txt"), "w", encoding="utf-8") as f:
                f.write("# name: P\n# commander: Thrasios, Triton Hero / Tymna the Weaver\n"
                        "1 Thrasios, Triton Hero\n1 Tymna the Weaver\n1 Sol Ring\n")
            i = issue(10, self.BODY, title="Priority deck: Partners")
            r = s.process_issue(i, d, s.load_existing(d))
            self.assertEqual(r["action"], "vote")

    def test_unlabeled_title_candidate(self):
        self.assertTrue(s.is_candidate({"title": "Priority deck: Partners", "labels": []}))
        self.assertTrue(s.is_candidate({"title": "x", "labels": [{"name": "deck-priority"}]}))
        self.assertFalse(s.is_candidate({"title": "Bug", "labels": []}))

    def test_unlabeled_processed_and_label_dry_run(self):
        with tempfile.TemporaryDirectory() as d:
            i = issue(9, self.BODY, title="Priority deck: Partners")
            i["labels"] = []
            r = s.process_issue(i, d, {})
            self.assertEqual(r["action"], "add")
            self.assertIn("# commander: Thrasios, Triton Hero + Tymna the Weaver", r["text"])
            self.assertNotIn("Fake Card", r["text"])


if __name__ == "__main__":
    unittest.main()
