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
# tier: seed
1 Brago, King Eternal
1 Sol Ring
1 Panharmonicon
```

- `# name:` and `# commander:` are required. Partners / backgrounds: separate with ` / ` or ` + `.
- `# url:`, `# submitted_by:`, `# issue:` are optional. `# votes: N` is added by the sync script when the same deck is
  submitted again; the audit counts that deck N times. Unknown or repeated headers are ignored.
- `# tier: seed` marks the maintainer's own decks (all 53 files that were here first). A file without it is a
  submission, the default. The sync script and the converter never write it (the converter only with `--seed`).
  The audit ranks lexicographically: the votes-weighted count from submitted decks first, seed decks only break
  ties, so any blocker found in a submitted deck outranks every blocker found only in seed decks. Reports show the
  submitted and seed counts in separate columns. A seed file counts 1 as seed weight; its `# votes: N` above 1
  (people who submitted the same deck, bumped by the sync script) count N-1 as submitted weight. A submission
  that is a duplicate of a seed deck in another file counts as submitted.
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
  (add `--seed` for the maintainer's own decks). The commander is the deck's `<bannerCard>` if it is in the `side`
  zone (plus a second side card only if it pairs legally: Partner, Partner with, Friends forever, Choose a
  Background, Doctor's companion); otherwise the side cards that are legal commanders (legendary creature, or "can be
  your commander"), looked up in the Forge cardsfolder (`FORGE_CARDSFOLDER` or `--cardsfolder`). If neither settles
  it the script warns and leaves `# commander:` empty to fix by hand. The audit's own `.cod` reader (`--extra-decks-dir`) uses the same detection. Other side-zone cards (sideboard, maybe-board)
  are dropped: they are not in the deck.

## Running the audit

```
cmake --build build --target deck_audit_driver
FORGE_CARDSFOLDER=<forge>/res/cardsfolder DECK_AUDIT_REPORT=deck-audit.md DECK_AUDIT_TSV=deck-audit-cards.tsv \
  build/tests/rules/deck_audit_driver [--extra-decks-dir <dir of .cod or .txt decks>]
```

Skips itself without `FORGE_CARDSFOLDER`. Takes about 80 seconds (it indexes the whole cardsfolder).
`DECK_AUDIT_DECKS` overrides the default `docs/priority-decks` directory; `DECK_AUDIT_EXTRA_DECKS_DIR` is the
environment form of `--extra-decks-dir`.

## Submitting from the game server

Logged-in (non-guest) players can submit a deck from the client (`Command_SubmitPriorityDeck`); the GitHub issue form
above keeps working as a second path. The server never touches git and needs nothing on its host beyond a rebuild: it
keeps a queue, and a script on the maintainer's own machine pulls from it.

1. **The server queues the deck.** The queue is on by default, in a `submissions` directory beside `servatrice.ini`
   (`[submissions] queue_path` overrides the location; an explicit empty value turns it off and the command is refused).
   Each accepted deck is one JSON file `deck-<UTC timestamp>-<8 hex>.json` (the file name without `.json` is the item's
   stable id), written as a `.tmp` file and renamed. The JSON holds `deck_name`, `commander`, `url`, `notes`, `decklist`
   (`N Card Name` lines), the submitter's username, the server version and the time. Validation at submit time: the
   decklist must parse, a commander must be found (the deck's banner card if it is in the list, else the `commander`
   field), and a deck identical to one still pending is refused. Limits: name 100 characters, commander 200, URL 300
   (http/https only), notes 1000, 1 to 250 card lines (count 1-99, name 100), control characters stripped. At most
   `max_per_day` (default 5) per account per kind (decks and issue reports are counted separately); the count is kept in
   memory, so a server restart resets it. Issue reports (`Command_SubmitIssueReport`) go into the same directory.
2. **An admin account pulls and acknowledges.** `Command_ListSubmissions` returns the pending items (id, kind, time,
   submitter, full JSON) oldest first; `Command_AckSubmissions` with a list of ids moves those items to `handled/`.
   Both are admin commands, so the account needs the server's admin level. Acknowledging an unknown or already handled
   id is not an error, so the pull script can be rerun safely. Deck items become files in this directory's format
   (`# name:`, `# commander:`, `# url:`, `# submitted_by:`, `# notes:`, then `N Card Name` lines; never a `# tier:`
   header) and are committed to the branch `priority-deck-submissions` with the maintainer's own `gh`/git login.
3. **`scripts/sync_priority_decks.py --from-branch commander/priority-deck-submissions --repo-dir <clone>`** (add
   `--apply`; `--no-issues` skips the GitHub issues) folds the files that branch adds relative to `--base-ref` (default
   `commander/commander-rules`) into `docs/priority-decks/`. A deck that matches an existing one (same commanders and
   card multiset) bumps its `# votes:` once per submission file instead of adding a copy, exactly like issues; a file
   already folded is skipped. Review the result in a normal PR to `commander-rules`.

## Pulling submissions: `scripts/pull_submissions.py`

Runs on the maintainer's own PC; the server host needs nothing. It logs in to the server as an admin account, lists
the queue, files issue reports as GitHub issues, writes priority decks to the `priority-deck-submissions` branch, and
acknowledges only what it filed or wrote.

One-time setup:

1. `pip install websockets grpcio-tools` (grpcio-tools supplies `protoc`; alternatively put a `protoc` on PATH, e.g.
   vcpkg's `tools/protobuf/protoc.exe`). The Python bindings are generated into a temp directory on every run from
   `libcockatrice_protocol/libcockatrice/protocol/pb/*.proto`; nothing generated is committed.
2. `gh auth login` (the account needs write access to the repo) and a clean clone for `--repo-dir` with push access.
3. Put the password in your user environment, never in an argument or file:
   `setx COCKATRICE_PASSWORD "..."` (then open a new terminal). The account must have the server's admin level, or
   the list command is refused. The script logs in with the plain password, so servers set to strict
   challenge-response only are not supported.

Run (dry run first; it prints what it would do and acknowledges nothing):

```
python scripts/pull_submissions.py --url wss://HOST:4748 --user ADMINNAME --repo-dir C:\path\to\clone --dry-run
python scripts/pull_submissions.py --url wss://HOST:4748 --user ADMINNAME --repo-dir C:\path\to\clone
```

Issues get labels `player-report` and `needs-triage` (created if missing) and a `submission-id: <id>` line in a fenced
context block; a rerun finds that line and skips. Decks are written as `<id>.txt` with `# submission:` and
`# deck_key:` headers; a deck whose id, deck_key or card list is already on the branch is skipped. Exit code 0 = all
fine, 1 = some item failed (kept in the queue, others still processed), 2 = could not connect, log in or list.
Then `scripts/sync_priority_decks.py --from-branch origin/priority-deck-submissions --apply` folds the decks in.

Optional Task Scheduler example (not created for you; add it yourself if you want it, with `COCKATRICE_PASSWORD`
set in your user environment so the task sees it):

```
schtasks /Create /SC DAILY /ST 09:00 /TN "PullCockatriceSubmissions" /TR "python C:\path\to\clone\scripts\pull_submissions.py --url wss://HOST:4748 --user ADMINNAME --repo-dir C:\path\to\clone"
```

## Triage gap reports

After `pull_submissions.py` has written gap reports to `--gaps-dir` (default `./gaps`), compare them with the plan, the
deck audit and the GitHub issues:

```
python scripts/triage_gaps.py --gaps-dir gaps --out triage.md            # dry run: report only
python scripts/triage_gaps.py --gaps-dir gaps --out triage.md --file     # file issues, comment on grown ones
```

Entries are grouped by reason code and card, with game, deck and distinct-player counts. Each group is classified
`existing-issue` (open or closed issue carries its dedupe marker or the reason code; number shown), `covered-by-plan`
(code appears in `--plan`, default the wiki `Plan.md`, or in `--audit`, default `deck-audit.md`) or `new`. With
`--file`, `new` groups with at least `--min-games` (default 3) games get an issue titled
`Unautomated: <reason> (<n> games)` with labels `gap-report` and `needs-triage`; existing issues get a comment only
when the game count grew since the last one. `--state-file` (default `triage-state.json`) remembers counts. The
dedupe key (`<reason>|<card>`) lives in a hidden `<!-- gap-key: ... -->` comment in the issue body, so nothing is filed
twice. No player names are written to the report or to issues. Needs `gh auth login`.
