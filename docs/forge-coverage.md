# Forge coverage snapshot

A ranked work queue for the Forge rules automation (see [forge-rules.md](forge-rules.md), build order step 8).
Pick the next step from the sole-blocker tables: a "sole blocker" is the only reason a face is not
automated, so fixing it automates every face counted against it.

This is a **snapshot** taken on 2026-12-04 against a local Forge `cardsfolder`. It goes stale as
the parser, the whitelist and Forge itself change; regenerate it rather than editing it by hand.
Only counts appear here: no card names and no Forge script text are copied into this repository.

Regenerate (PowerShell, from a build with `-DTEST=1`; takes a minute or two in a Debug build):

```
$env:FORGE_CARDSFOLDER = "<forge>/forge-gui/res/cardsfolder"
$env:FORGE_COVERAGE_OUT = "docs/forge-coverage.md"   # Markdown body, without this header
forge_coverage_test --gtest_filter=ForgeCoverage.Report
```

The test also prints the longer plain-text report (all blocking reasons, unknown line keys) to
stdout, or to `FORGE_COVERAGE_REPORT` if set. The test overwrites the output file with the body
only, so re-add this header (copy it from git) after regenerating.

## Totals

- Files: 34482, faces: 35471
- Faces with anything automated: 1594 (4.5%)
- Faces with no abilities, statics or replacements: 2475 (7.0%)
- Faces with abilities, all automated: 1023 (2.9%)
- Faces vetoed by a static or replacement: 7576 (21.4%)
- Abilities supported: 1276 / 36319 (3.5%)
- Spell abilities (SP$) supported: 541 / 7774 (7.0%)

## Sole blockers

17760 faces have exactly one blocking reason (fixing it automates the face); 14213 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 543 | `api:Charm` |
| 456 | `api:Pump` |
| 308 | `api:Token` |
| 167 | `api:PumpAll` |
| 161 | `api:Counter` |
| 151 | `api:Effect` |
| 140 | `api:Discard` |
| 107 | `api:Dig` |
| 104 | `api:DamageAll` |
| 74 | `api:ChangeZoneAll` |
| 66 | `api:Animate` |
| 58 | `api:PutCounter` |
| 58 | `damage:cards-only` |
| 55 | `targets:many` |
| 45 | `api:RepeatEach` |
| 45 | `expr:GainLife.LifeAmount` |
| 44 | `expr:DealDamage.NumDmg` |
| 41 | `zone:ChangeZone.Origin.Graveyard` |
| 40 | `api:Scry` |
| 38 | `api:CopyPermanent` |
| 36 | `expr:Draw.NumCards` |
| 35 | `api:Sacrifice` |
| 34 | `api:Mill` |
| 29 | `api:AnimateAll` |
| 29 | `api:GainControl` |
| 25 | `api:Mana` |
| 22 | `api:DelayedTrigger` |
| 22 | `api:Surveil` |
| 21 | `api:Tap` |
| 18 | `api:Repeat` |
| 16 | `api:PreventDamage` |
| 15 | `api:CopySpellAbility` |
| 14 | `api:Branch` |
| 13 | `api:GenericChoice` |
| 13 | `valid:powerGE4` |
| 13 | `valid:withFlying` |
| 12 | `api:AddTurn` |
| 12 | `api:DigUntil` |
| 12 | `defined:LoseLife.TargetedController` |
| 11 | `api:Proliferate` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 4313 | `trigger:ChangesZone` |
| 1201 | `trigger:Phase` |
| 876 | `trigger:Attacks` |
| 840 | `api:Pump` |
| 822 | `trigger:SpellCast` |
| 538 | `api:Mana` |
| 524 | `trigger:DamageDone` |
| 157 | `api:Effect` |
| 142 | `api:Token` |
| 141 | `api:PutCounter` |
| 132 | `api:Regenerate` |
| 131 | `trigger:AttackersDeclared` |
| 98 | `trigger:DamageDoneOnce` |
| 96 | `api:Tap` |
| 94 | `trigger:TurnFaceUp` |
| 88 | `api:PumpAll` |
| 88 | `trigger:AttackerBlocked` |
| 82 | `trigger:SetInMotion` |
| 79 | `api:Animate` |
| 76 | `trigger:Drawn` |
| 72 | `trigger:Taps` |
| 68 | `trigger:BecomesTarget` |
| 66 | `api:Discard` |
| 57 | `trigger:ChangesZoneAll` |
| 53 | `api:PreventDamage` |
| 52 | `trigger:AttackerBlockedByCreature` |
| 49 | `api:Counter` |
| 48 | `api:Untap` |
| 48 | `trigger:LifeGained` |
| 45 | `trigger:CrankContraption` |
| 42 | `trigger:Cycled` |
| 42 | `trigger:Discarded` |
| 37 | `zone:ChangeZone.Origin.Graveyard` |
| 35 | `trigger:TapsForMana` |
| 34 | `api:DamageAll` |
| 33 | `api:SetState` |
| 33 | `trigger:Sacrificed` |
| 32 | `trigger:AttackerUnblocked` |
| 32 | `trigger:Mutates` |
| 31 | `api:Dig` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 254 | `static-param:Continuous.AddKeyword` |
| 185 | `static:ReduceCost` |
| 157 | `static:CantBlockBy` |
| 153 | `replacement:Moved` |
| 122 | `static-param:Continuous.AffectedDefined` |
| 120 | `replacement:DamageDone` |
| 53 | `static-param:Continuous.AddAbility` |
| 49 | `static-param:Continuous.AddTrigger` |
| 46 | `static:CantBlock` |
| 40 | `static:CantAttack` |
| 39 | `static:AlternativeCost` |
| 38 | `static:MustAttack` |
| 37 | `static:RaiseCost` |
| 29 | `static:CantBeCast` |
| 27 | `replacement:Counter` |
| 21 | `static:OptionalAttackCost` |
| 20 | `replacement:Draw` |
| 20 | `replacement:Untap` |
| 20 | `static:CastWithFlash` |
| 20 | `static:MinMaxBlocker` |
| 18 | `replacement:CreateToken` |
| 16 | `static:CanAttackDefender` |
| 16 | `static:CantAttack,CantBlock` |
| 14 | `static:CantAttackUnless` |
| 14 | `static:Panharmonicon` |
| 13 | `replacement:AddCounter` |
| 11 | `static-param:Continuous.AddType` |
| 11 | `static:CantBeActivated` |
| 10 | `static:CantAttack,CantBlock,CantBeActivated` |
| 9 | `replacement:ProduceMana` |
| 9 | `static:IgnoreLandWalk` |
| 8 | `static-param:Continuous.Condition` |
| 8 | `static:AssignCombatDamageAsUnblocked` |
| 8 | `static:CantTarget` |
| 7 | `static:UntapOtherPlayer` |
| 6 | `replacement:GainLife` |
| 6 | `static-param:Continuous.RaiseMaxHandSize` |
| 6 | `static:DisableTriggers` |
| 5 | `replacement:LifeReduced` |
| 5 | `static-param:Continuous.AddStaticAbility` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 9295 | `(trigger)` | `trigger:ChangesZone` 4313, `trigger:Phase` 1201, `trigger:Attacks` 876 |
| 1296 | `Pump` | `api:Pump` 1296 |
| 808 | `(static)` | `static:ReduceCost` 185, `static:CantBlockBy` 157, `static:CantBlock` 46 |
| 563 | `Mana` | `api:Mana` 563 |
| 562 | `Charm` | `api:Charm` 562 |
| 538 | `(static-param)` | `static-param:Continuous.AddKeyword` 254, `static-param:Continuous.AffectedDefined` 122, `static-param:Continuous.AddAbility` 53 |
| 450 | `Token` | `api:Token` 450 |
| 408 | `(replacement)` | `replacement:Moved` 153, `replacement:DamageDone` 120, `replacement:Counter` 27 |
| 308 | `Effect` | `api:Effect` 308 |
| 255 | `PumpAll` | `api:PumpAll` 255 |
| 210 | `Counter` | `api:Counter` 210 |
| 206 | `Discard` | `api:Discard` 206 |
| 200 | `(expr)` | `expr:DealDamage.NumDmg` 74, `expr:GainLife.LifeAmount` 61, `expr:Draw.NumCards` 43 |
| 199 | `PutCounter` | `api:PutCounter` 199 |
| 177 | `(valid)` | `valid:powerGE4` 14, `valid:withFlying` 14, `valid:attacking` 11 |
| 145 | `Animate` | `api:Animate` 145 |
| 140 | `Regenerate` | `api:Regenerate` 140 |
| 138 | `DamageAll` | `api:DamageAll` 138 |
| 138 | `Dig` | `api:Dig` 138 |
| 117 | `Tap` | `api:Tap` 117 |
| 91 | `ChangeZoneAll` | `api:ChangeZoneAll` 91 |
| 81 | `(targets)` | `targets:many` 58, `targets:none` 23 |
| 78 | `(zone)` | `zone:ChangeZone.Origin.Graveyard` 78 |
| 77 | `(damage)` | `damage:cards-only` 77 |
| 69 | `PreventDamage` | `api:PreventDamage` 69 |
| 60 | `Mill` | `api:Mill` 60 |
| 58 | `CopyPermanent` | `api:CopyPermanent` 58 |
| 53 | `Scry` | `api:Scry` 53 |
| 51 | `RepeatEach` | `api:RepeatEach` 51 |
| 51 | `Untap` | `api:Untap` 51 |
| 49 | `GainControl` | `api:GainControl` 49 |
| 40 | `Draw` | `param:Draw.ValidTgts` 14, `param:Draw.CheckSVar` 5, `param:Draw.ReduceCost` 5 |
| 39 | `CopySpellAbility` | `api:CopySpellAbility` 39 |
| 38 | `Sacrifice` | `api:Sacrifice` 38 |
| 36 | `SetState` | `api:SetState` 36 |
| 33 | `AnimateAll` | `api:AnimateAll` 33 |
| 31 | `Protection` | `api:Protection` 31 |
| 30 | `Surveil` | `api:Surveil` 30 |
| 28 | `DelayedTrigger` | `api:DelayedTrigger` 28 |
| 24 | `PutCounterAll` | `api:PutCounterAll` 24 |

