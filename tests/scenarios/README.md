# Scenario files

`scenario_runner` plays every `*.json` here (and under `matrix/`) in-process: a real `Server_Game`, two quiet players,
fixed RNG, real Forge scripts from `FORGE_CARDSFOLDER`, commands through `Server_Player::processGameCommand`. A file holds
one scenario object or an array of them. Run `verify.sh server <worktree>` (build and run) or `verify.sh scenarios
<worktree>` (run only). Under bare ctest the cases skip without `FORGE_CARDSFOLDER`; `VERIFY_STRICT=1` makes that a failure.

Setup may shortcut, steps may not: a step must be a command the client really sends for that gesture.

```
name, origin, automate (default true)
xfail          optional: a reason. The scenario is expected to fail; it is reported XFAIL. If it passes, the run fails
               ("remove xfail"). Use it for a scenario that waits on an unmerged PR.
cards          names, or {"name":..,"file":"v/valakut_awakening_valakut_stoneforge.txt"} when the script path differs
tokens         token script names (tokenscripts/<name>.txt)
setup          active "A"|"B", phase (untap upkeep draw main1 begin_combat declare_attackers declare_blockers
               combat_damage end_combat main2 end), and per player "A"/"B": hand, battlefield, graveyard, exile, stack
               (names, or {"name":..,"tapped":true}), library_top (first = top). "Name#2" is the second copy.
steps[]        by ("A"), do, ui (documentation of the client gesture), expect
  do           set_attr {card, attr: tapped|active_face|annotation, value}   move {card, from, to, face?, face_down?}
               declare_attacker {card, defender:{player}}   confirm_combat   activate {card, index}   tap_for_mana {card, index, choice[]}
               resolve {card}   resolve_offer {source}   answer_prompt {pick:[names] | options:[ints], cancel?}
  expect       zones {"A.hand":[names]} (exact multiset; "A.library_top" is a prefix), cards [{name, owner?, zone?,
               tapped?, face?, zone_is?, counters?}], offers [{owner, source}] (exact), prompt {kind, min, max},
               life {"A":39}, refused "substring" (the command must be refused with that reason)
```

Matrix files (`matrix/`) list every path that changes one piece of state. `matrix/taps.json` rows: by hand, by attacking,
for mana. Still missing (a new way to tap a permanent needs a new row): a T-cost ability, a Tap effect, tap-all.
