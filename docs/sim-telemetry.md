# sim_runner telemetry and Suite 3 flags

`tests/sim/sim_runner.cpp` prints one line per game, `[  TELEMETRY ] {json}`, and appends the same JSON line to the file
given by `--telemetry <file>`. Fields:

| Field | Meaning |
|---|---|
| `tier` | `A` (synthetic pod), `B` (real Forge decks) or `single` (a `--decks` run) |
| `seed`, `turns_requested`, `policy`, `probe_undo`, `invariants` | the run's inputs (the repro line in a failure bundle carries them too) |
| `result`, `error` | `pass` or `fail`; the first failing invariant, with its diff |
| `turns_played`, `spells_cast`, `attacks` | game length and activity (turns counts every seat's turn) |
| `wall_ms` | wall-clock time of the game |
| `invariant_checks`, `parity_checks` | how often Invariants 2+3 and the reconnect-parity check 4 ran |
| `mana.taps` | `Command_TapForMana` sent for automated payments |
| `mana.produced` | mana the taps added to pools (pool total after minus before) |
| `mana.spent` | mana `Command_PayCost` took from pools |
| `mana.floating_lost` | mana the server emptied from a pool when the step changed. `0` means none was floating (or the server does not drain it) |
| `mana.tap_refused`, `mana.pay_refused` | automated taps or payments the server refused (a not-paid answer counts) |
| `mana.refusals` | one `MANA_REFUSED` / `PAY_NOT_PAID` / `PAY_REFUSED` line per refusal |
| `probe.resolve`, `probe.combat_damage`, `probe.mana` | undo/redo probes run |
| `probe.undo_refused` | probes where the server refused the undo (and the state was verified unchanged) |
| `probe.prompt_undo_warnings` | resolves that paused on a prompt whose undo or redo did not restore the state: a list of gaps, not failures |
| `probe.xfails` | known server bugs the probe hit, with a note; not failures |
| `adversarial_responses` | instants cast by the adversarial policy out of turn or in response |

## Flags

- `--probe-undo [--probe-rate N]`: at N percent (default 25) of resolves, mana taps and combat-damage steps, capture the full
  state (every card of every zone as `ServerInfo_Card`, counters, mana pool, and the omniscient snapshot without its player
  list), undo, assert the state equals the one before the action, then redo and assert it equals the state before the undo.
  Strict for completed resolves, combat damage and `Command_UndoMana`; a resolve that paused on a prompt is a soft warning.
  Library order is compared only when the resolve did not use the rng. Trigger offers are compared by source, not id.
  A mismatch fails with invariant `5 undo probe`, the action and the diff in `violation.txt` and `last30.txt`.
- `--policy=adversarial`: legal but unusual choices: random targets (self included), prompt answers at the min or max,
  declined UNLESS_PAY, lopsided DIVIDE, shuffled orders, X at 0 or the maximum, instants held back and cast in response to
  every spell and at every step change, partial and split attacks, random blocks.
- `--invariants=every|turn|end` (default `turn`): `every` checks after each command (reconnect parity once per phase), `turn`
  after each turn, `end` once at the end of the game. A failure found later than `every` still has the full command log.
  Seed 1, Tier A, run in parallel with other games: every 48.6 s, turn about 26 s, end 15.9 s.
- `SIM_SUITE3=1` enables the `Suite3*` gtest cases (probe on Tier A and B, adversarial on Tier A).

## Known server bugs the probe reports (XFAIL)

The list is `Sim::knownXfails()` in `sim_runner.cpp`. Each entry matches the exact shape of its bug (trigger-offer ids only,
or the pt field only), so any other mismatch still fails hard. #333 fixed the three earlier XFAILs (arrow lost on undo, trigger
re-offered under a new id on undo, battlefield x/y swap); ids and positions are compared exactly again.

Repro for all: `sim_runner --decks tests/sim/decks/*.cod --cards $FORGE_CARDSFOLDER --seed N --turns 8 --policy P --probe-undo --probe-rate 100`
(4 players).

Reported as XFAIL (in the list):
- `redo-trigger-id`: redoing a resolve gives its trigger a new card id (undo is exact). Seen on most seeds, e.g. seed 1 normal.
- `refused-undo-combat-pt`: a refused undo after combat damage changes a creature's pt (3/1 becomes 1/1). Seed 5 normal, seed 8 adversarial.

Not suppressed, still failing hard (new findings, no XFAIL entry yet):
- `sim-hang-60-actions`: "1 hang: more than 60 actions in one phase". Seed 3 normal hangs WITHOUT `--probe-undo`, so it is not an undo
  bug. With the probe, seeds 3 normal, 2 and 3 adversarial hang; seed 2 normal hangs only after a probe xfail.
- `undo-resolve-trigger-lost` (FIXED in #undo-fix4): the graveyard-origin ChangeZone offered battlefield cards as targets; the answer was refused, the trigger resolve never recorded, and the probe's undo undid the earlier spell resolve.
- `undo-resolve-izzet-charm`: undo of Izzet Charm leaves life counters changed (A 28 vs 30, B 32 vs 34) and a Guttersnipe trigger on
  the stack. Seed 4 normal.
- `undo-combat-damage-issues`: undo of combat damage loses `combat.issue` entries (Adanto Vanguard static can't be evaluated).
  Seed 4 adversarial.
- `redo-combat-damage-trigger`: redo of combat damage loses a Zulaport Cutthroat trigger on the stack. Seed 7 adversarial.
