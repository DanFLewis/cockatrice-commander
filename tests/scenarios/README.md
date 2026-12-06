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

4-player Commander (design-4p-simulator Suite 1) lives in `commander4p/`. Extra keys: `players` (2 default; 4 seats A-D),
`commander` (true turns on commander rules: command zone, tax and commander-damage counters; life is 40 either way), setup
`command` (cards put in the command zone, which designates them commanders). Extra verbs: `next_turn`, `set_phase {phase}`,
`next_phase`, `concede`, `pay_cost {card, from?, preview?, sources:[{card,index,choice[]}]}`, `declare_blocker {card, attacker,
attacker_owner}`, `confirm_blockers`, `deal_combat_damage`, `undo {what: resolve|mana}`, `assert_reconnect_parity` (every seat's
snapshot reproducible, no seat sees another's hand or library names). Extra expects: `tax {"A:Name":n}`, `commander_damage
{"victim:owner:Name":n}`, `conceded {"B":true}`, `active "C"`, `phase`, `offer_order ["A","B",..]` (stack order of offered triggers).

Matrix files (`matrix/`) list every path that changes one piece of state. `matrix/taps.json` rows: by hand, by attacking,
for mana. Still missing (a new way to tap a permanent needs a new row): a T-cost ability, a Tap effect, tap-all.
