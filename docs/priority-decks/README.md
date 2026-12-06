# Priority decks

Commander decks that players actually run. `tests/rules/deck_audit_driver.cpp` reads every `*.txt` here and ranks
the rules-automation blockers by how many decks run each blocked card, so the rules work follows what people play.
Only card lists are stored: URLs can rot or sit behind anti-bot walls, a list always works offline.

## File format

One deck per file, `docs/priority-decks/<slug>.txt`:

```text
# name: Brago Flicker
# commander: Brago, King Eternal
# url: https://archidekt.com/decks/...
# submitted_by: @username
# issue: DanFLewis/cockatrice-commander#310
1 Brago, King Eternal
1 Sol Ring
1 Panharmonicon
```

- `# name:` and `# commander:` are required. Partners / backgrounds: separate with ` / ` or ` + `.
- `# url:`, `# submitted_by:`, `# issue:` are optional. `# votes: N` is added by the sync script when the same deck is
  submitted again; the audit counts that deck N times. Unknown or repeated headers are ignored.
- Then `N Card Name` lines (`1x` also parses). Include the commander(s). Split and double-faced cards use `Front // Back`.
  Basic lands are skipped by the audit.

## Duplicates

Two files with the same commander set and the same card multiset (names folded: case, accents, quotes, spacing) are
one deck. The dedup hash is the SHA-256 of that normalized form (`scripts/cod_to_priority_deck.py --hash FILE`). The
audit counts such a pair once; the converter refuses to write a duplicate.

## How to submit

- Open an issue with the "Priority deck" form (label `deck-priority`): name, commander(s), optional URL, plain-text list.
- Or send a pull request adding a `.txt` file in the format above.
- From a Cockatrice `.cod` deck: `python scripts/cod_to_priority_deck.py my.cod [--url URL] [--submitted-by @me]`
  (the `side` zone is read as the commander).

## Running the audit

```
cmake --build build --target deck_audit_driver
FORGE_CARDSFOLDER=<forge>/res/cardsfolder DECK_AUDIT_REPORT=deck-audit.md DECK_AUDIT_TSV=deck-audit-cards.tsv \
  build/tests/rules/deck_audit_driver [--extra-decks-dir <dir of .cod or .txt decks>]
```

Skips itself without `FORGE_CARDSFOLDER`. Takes about 80 seconds (it indexes the whole cardsfolder).
`DECK_AUDIT_DECKS` overrides the default `docs/priority-decks` directory; `DECK_AUDIT_EXTRA_DECKS_DIR` is the
environment form of `--extra-decks-dir`.
