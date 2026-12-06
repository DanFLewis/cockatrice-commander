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

## Submitting from the game server

Logged-in (non-guest) players can submit a deck from the client (`Command_SubmitPriorityDeck`); the GitHub issue form
above keeps working as a second path. Nothing in the C++ server touches git, so there are three separate steps.

1. **The server stores the deck.** Set `[priority_decks] submissions_path` in `servatrice.ini` (empty = feature off, the
   command is refused). Each accepted deck is one file `<slug>-<UTC timestamp>.txt` in that directory, written as a
   `.tmp` file and renamed. Format: `# name:`, `# commander:`, `# url:` (if given), `# submitted_by: <server username>`,
   `# notes:` (if given, flattened to one line), then `N Card Name` lines. There is never a `# tier:` header (tiers are
   set by maintainers). `deck_audit_driver` ignores `# notes:` like any unknown header. Limits: name 100 characters,
   commander 200, URL 300 (http/https only), notes 1000, 1 to 250 card lines (count 1-99, name 100), control characters
   stripped. At most `max_per_day` (default 5) decks per user per day; the count is kept in memory, so a server restart
   resets it.
2. **`scripts/push_priority_submissions.sh <clone> <submissions_dir> [remote]`** copies new files into
   `docs/priority-decks/` of a dedicated clone, commits them ("Add N priority deck submission(s) from the game server")
   and pushes them to the branch `priority-deck-submissions` of the remote (default name `commander`). It never pushes
   to `commander-rules` or any other branch and never force-pushes; if the push is rejected it fetches, merges the remote
   branch and retries once. Files are deleted from the submissions directory only after the push succeeded, so a failed
   run is simply retried next time; a run with no new files does nothing. Works in Git Bash on Windows.
3. **`scripts/sync_priority_decks.py --from-branch commander/priority-deck-submissions --repo-dir <clone>`** (add
   `--apply`; `--no-issues` skips the GitHub issues) folds the files that branch adds relative to `--base-ref` (default
   `commander/commander-rules`) into `docs/priority-decks/`. A deck that matches an existing one (same commanders and
   card multiset) bumps its `# votes:` once per submission file instead of adding a copy, exactly like issues; a file
   already folded is skipped. Review the result in a normal PR to `commander-rules`.

### One-time setup (repo owner)

The host running the server needs git credentials that can write to the repository. The scripts create no keys or tokens.

- Make a dedicated clone: `git clone git@github.com:DanFLewis/cockatrice-commander.git /srv/priority-deck-clone && git -C
  /srv/priority-deck-clone remote rename origin commander`.
- Create a deploy key with write access to the repository (GitHub, Settings, Deploy keys, "Allow write access"), install
  the private key for the user that runs the script, and make git use it (for example `core.sshCommand = ssh -i
  ~/.ssh/priority_deploy -o IdentitiesOnly=yes`). A deploy key can push any branch, so enable branch protection on
  `commander-rules` to keep it from being pushed to by anything else. On a Windows host an existing Git Credential Manager
  login works instead.

### Scheduling

Cron (hourly):

```
17 * * * * /srv/cockatrice/scripts/push_priority_submissions.sh /srv/priority-deck-clone /var/lib/servatrice/priority-submissions commander >>/var/log/priority-push.log 2>&1
```

systemd timer: a `oneshot` service with `ExecStart=/srv/cockatrice/scripts/push_priority_submissions.sh /srv/priority-deck-clone /var/lib/servatrice/priority-submissions`
and a timer with `OnCalendar=hourly`, `Persistent=true`.

Windows Task Scheduler (hourly, Git for Windows installed):

```
schtasks /Create /SC HOURLY /TN "PriorityDeckPush" /TR "\"C:\Program Files\Git\bin\bash.exe\" C:/cockatrice/scripts/push_priority_submissions.sh C:/priority-deck-clone C:/servatrice/priority-submissions commander"
```
