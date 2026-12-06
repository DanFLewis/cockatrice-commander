"""Tests for scripts/cod_to_priority_deck.py: run `python -m unittest tests/scripts/test_cod_to_priority_deck.py`."""
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "..", "..", "scripts", "cod_to_priority_deck.py")
sys.path.insert(0, os.path.join(HERE, "..", "..", "scripts"))
import cod_to_priority_deck as c  # noqa: E402


def info(**kw):
    base = {"legal": False, "partner": None, "partner_with": [], "background": False,
            "choose_background": False, "doctor": False, "companion": False}
    base.update(kw)
    return base


CARDS = {
    "Boss": info(legal=True),
    "Other Legend": info(legal=True),
    "Partner A": info(legal=True, partner="generic"),
    "Partner B": info(legal=True, partner="generic"),
    "Partner C": info(legal=True, partner="generic"),
    "Friend A": info(legal=True, partner="Friends forever"),
    "Friend B": info(legal=True, partner="Friends forever"),
    "Pia": info(legal=True, partner_with=[c.fold("Nalaar")]),
    "Nalaar": info(legal=True, partner_with=[c.fold("Pia")]),
    "Hero": info(legal=True, choose_background=True),
    "Acolyte": info(legal=True, background=True),
    "Doc": info(legal=True, doctor=True),
    "Companion": info(legal=True, companion=True),
    "Sideboard Spell": info(),
    "Sol Ring": info(),
}


def pick(side, banner=""):
    return c.pick_commanders(side, banner, CARDS.get)


class BannerPath(unittest.TestCase):
    def test_banner_in_side_is_the_commander(self):
        self.assertEqual(pick(["Other Legend", "Sideboard Spell", "Boss"], "Boss"), (["Boss"], None))

    def test_banner_takes_a_legal_partner(self):
        for a, b in (("Partner A", "Partner B"), ("Friend A", "Friend B"), ("Pia", "Nalaar"), ("Hero", "Acolyte"),
                     ("Doc", "Companion")):
            self.assertEqual(pick(["Sideboard Spell", b, a], a), ([a, b], None), (a, b))

    def test_banner_does_not_take_an_unpaired_legend(self):
        self.assertEqual(pick(["Partner A", "Friend A", "Other Legend"], "Partner A"), (["Partner A"], None))

    def test_banner_with_several_partners_is_ambiguous_but_keeps_banner(self):
        cmd, warning = pick(["Partner A", "Partner B", "Partner C"], "Partner A")
        self.assertEqual(cmd, ["Partner A"])
        self.assertIn("several", warning)


class LegalFilterPath(unittest.TestCase):
    def test_no_banner_one_legal_card(self):
        self.assertEqual(pick(["Sideboard Spell", "Sol Ring", "Boss"]), (["Boss"], None))

    def test_banner_not_in_side_falls_back(self):
        self.assertEqual(pick(["Sideboard Spell", "Boss"], "Not In Side"), (["Boss"], None))

    def test_legal_pair(self):
        self.assertEqual(pick(["Sol Ring", "Partner B", "Partner A"]), (["Partner B", "Partner A"], None))

    def test_lone_side_card_without_card_data(self):
        self.assertEqual(c.pick_commanders(["Mystery"], "", lambda n: None), (["Mystery"], None))


class UndecidedPath(unittest.TestCase):
    def test_two_unpaired_legends_warn_and_stay_empty(self):
        cmd, warning = pick(["Boss", "Other Legend", "Sol Ring"])
        self.assertEqual(cmd, [])
        self.assertIn("cannot tell", warning)

    def test_no_card_data_warns(self):
        cmd, warning = c.pick_commanders(["A", "B", "C"], "", lambda n: None)
        self.assertEqual(cmd, [])
        self.assertTrue(warning)


COD = """<cockatrice_deck version="1"><deckname>T</deckname><bannerCard providerId="">{banner}</bannerCard>
<zone name="main"><card number="1" name="Sol Ring"/><card number="20" name="Forest"/></zone>
<zone name="side"><card number="1" name="Boss"/><card number="1" name="Sideboard Spell"/></zone></cockatrice_deck>"""


class Cli(unittest.TestCase):
    def run_cli(self, *extra, banner="Boss"):
        with tempfile.TemporaryDirectory() as d:
            cod = os.path.join(d, "t.cod")
            with open(cod, "w", encoding="utf-8") as f:
                f.write(COD.format(banner=banner))
            out = os.path.join(d, "out")
            r = subprocess.run([sys.executable, "-I", SCRIPT, cod, "-o", out, *extra], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            with open(os.path.join(out, "t.txt"), encoding="utf-8") as f:
                return f.read(), r.stderr

    def test_default_is_a_submission_without_tier_header(self):
        text, _ = self.run_cli()
        self.assertNotIn("tier:", text)
        self.assertIn("# commander: Boss", text)

    def test_seed_flag_writes_tier_seed(self):
        text, _ = self.run_cli("--seed")
        self.assertIn("# tier: seed", text.splitlines()[:4])

    def test_non_commander_side_card_is_dropped(self):
        text, _ = self.run_cli()
        self.assertNotIn("Sideboard Spell", text)
        self.assertIn("1 Boss", text)
        self.assertIn("1 Sol Ring", text)

    def test_undecided_commander_warns_and_keeps_side_cards(self):
        text, err = self.run_cli(banner="")
        self.assertIn("WARNING", err)
        self.assertIn("# commander: \n", text)
        self.assertIn("1 Sideboard Spell", text)


if __name__ == "__main__":
    unittest.main()
