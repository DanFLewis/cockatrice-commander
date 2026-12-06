# cockatrice-commander (server + rules engine)

Fork of Cockatrice. Default branch: `commander-rules` (README.md is upstream boilerplate — ignore it).
Work here = Forge-script rules automation for Servatrice; the web client is the sibling repo
`../webatrice`.

## Read only what the task needs
- Principles + slice checklist: `docs/rules-design-approach.md` (short; read before a new slice).
- Rules status/plan: `docs/forge-rules.md` — grep the heading or API you need, don't read all 470 lines.
- What to build next: `docs/forge-coverage.md` "Sole blockers" tables (generated; never hand-edit).
- Protocol numbers: `docs/proto-registry.md`; `proto_numbers_test` enforces no collisions.

## Code map
- Parser/specs (no server deps): `libcockatrice_rules/libcockatrice/rules/` (`*_spec.{h,cpp}`, `effects/`,
  `effect_registry.*`). Tests: `tests/rules/<name>_test.cpp`.
- Server resolve/triggers/prompts: `libcockatrice_network/libcockatrice/network/server/remote/game/`
  (`server_game.cpp` is huge — grep, then read ranges). Tests: `tests/movecard_tests/*_test.cpp`.
- Protobuf: `libcockatrice_protocol/libcockatrice/protocol/pb/*.proto`.

## Build & test (always via the quiet wrapper)
```
tools/claude/check.sh <test_target> [-R 'Suite.*']   # builds target, runs matching ctest, prints failures only
tools/claude/check.sh                                # build everything, no tests
```
`build/` is a configured Ninja tree (Release, server + TEST). Never `cat`/grep inside `build/`.
Format with `./format.sh` on touched files only.

## Conventions
- One slice = one PR from `commander-rules`; no stacked branches. Parser slice, then server slice, then
  webatrice slice. Branch names are the slice tag (e.g. `mana-sub`), PR titles `TAG: summary`.
- Rules are generic: never branch on a card name. Unsupported → stay manual with a coverage reason.
- Every automated action undoable as one unit; refusals change nothing.
