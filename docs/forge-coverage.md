# Forge coverage snapshot

A ranked work queue for the Forge rules automation (see [forge-rules.md](forge-rules.md), build order step 8).
Pick the next step from the sole-blocker tables: a "sole blocker" is the only reason a face is not
automated, so fixing it automates every face counted against it.

This is a **snapshot** taken on 2026-12-05 against a local Forge `cardsfolder`. It goes stale as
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
- Faces with anything automated: 5469 (15.4%)
- Faces with no abilities, statics or replacements: 2475 (7.0%)
- Faces with abilities, all automated: 3993 (11.3%)
- Faces vetoed by a static or replacement: 6805 (19.2%)
- Abilities supported: 5357 / 36319 (14.7%)
- Spell abilities (SP$) supported: 1621 / 7774 (20.9%)

## Sole blockers

13130 faces have exactly one blocking reason (fixing it automates the face); 15873 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 200 | `api:Effect` |
| 145 | `targets:many` |
| 118 | `api:Dig` |
| 109 | `expr:DealDamage.NumDmg` |
| 92 | `api:Animate` |
| 83 | `api:ChangeZoneAll` |
| 82 | `api:Scry` |
| 75 | `zone:ChangeZone.Origin.Graveyard` |
| 65 | `expr:Token.TokenAmount` |
| 52 | `param:Counter.UnlessCost` |
| 50 | `expr:GainLife.LifeAmount` |
| 45 | `api:CopyPermanent` |
| 45 | `api:DelayedTrigger` |
| 45 | `api:RepeatEach` |
| 38 | `api:AnimateAll` |
| 37 | `api:Surveil` |
| 37 | `expr:Draw.NumCards` |
| 36 | `expr:DamageAll.NumDmg` |
| 35 | `api:GainControl` |
| 34 | `param:Discard.Mode` |
| 28 | `api:Mana` |
| 27 | `prompt:after-draw` |
| 26 | `token-owner:TargetedController` |
| 21 | `api:PreventDamage` |
| 20 | `expr:Pump.NumAtt` |
| 20 | `valid:nonBlack` |
| 19 | `api:Investigate` |
| 19 | `api:UntapAll` |
| 18 | `api:Proliferate` |
| 18 | `api:Repeat` |
| 16 | `api:CopySpellAbility` |
| 15 | `api:Regenerate` |
| 15 | `defined:DealDamage.TargetedController` |
| 15 | `defined:LoseLife.TargetedController` |
| 15 | `param:DealDamage.ReplaceDyingDefined` |
| 14 | `api:Amass` |
| 14 | `api:Branch` |
| 14 | `api:PermanentCreature` |
| 14 | `api:RollDice` |
| 13 | `api:DigUntil` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 964 | `api:Mana` |
| 957 | `trigger:Attacks` |
| 788 | `trigger:Phase` |
| 543 | `trigger:DamageDone` |
| 535 | `trigger:SpellCast` |
| 228 | `api:Effect` |
| 199 | `targets:none` |
| 155 | `trigger:AttackersDeclared` |
| 145 | `api:Regenerate` |
| 127 | `api:Animate` |
| 126 | `zone:ChangeZone.Origin.Graveyard` |
| 108 | `trigger:DamageDoneOnce` |
| 107 | `api:Dig` |
| 100 | `trigger:TurnFaceUp` |
| 91 | `expr:DealDamage.NumDmg` |
| 91 | `trigger:AttackerBlocked` |
| 83 | `trigger:Drawn` |
| 82 | `trigger:SetInMotion` |
| 73 | `trigger:Taps` |
| 70 | `trigger:BecomesTarget` |
| 67 | `api:Scry` |
| 64 | `trigger:ChangesZoneAll` |
| 60 | `api:PreventDamage` |
| 60 | `trigger:LifeGained` |
| 56 | `prompt:after-draw` |
| 56 | `trigger:Cycled` |
| 54 | `expr:GainLife.LifeAmount` |
| 53 | `trigger:AttackerBlockedByCreature` |
| 49 | `trigger:Discarded` |
| 49 | `trigger:Sacrificed` |
| 48 | `api:Surveil` |
| 47 | `api:SetState` |
| 46 | `param:ChangeZone.Duration` |
| 45 | `trigger:CrankContraption` |
| 44 | `expr:Token.TokenAmount` |
| 42 | `targets:many` |
| 41 | `api:GainControl` |
| 40 | `api:ChangeZoneAll` |
| 38 | `api:ImmediateTrigger` |
| 37 | `trigger:TapsForMana` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 223 | `static:ReduceCost` |
| 184 | `static-param:Continuous.AffectedDefined` |
| 167 | `static:CantBlockBy` |
| 127 | `static-param:Continuous.AddKeyword` |
| 65 | `static:AlternativeCost` |
| 51 | `static:CantBlock` |
| 44 | `static-param:Continuous.IsPresent` |
| 43 | `static:CantAttack` |
| 42 | `static-param:Continuous.AddAbility` |
| 42 | `static:MustAttack` |
| 39 | `static-param:Continuous.Condition` |
| 39 | `static:RaiseCost` |
| 36 | `static-param:Continuous.AddTrigger` |
| 34 | `replacement:DamageDone.Prevent` |
| 31 | `static:CantBeCast` |
| 24 | `static:CastWithFlash` |
| 23 | `replacement:Untap` |
| 23 | `static:MinMaxBlocker` |
| 22 | `replacement:Moved.LandTapped` |
| 22 | `static:CantAttack,CantBlock` |
| 21 | `replacement:DamageDone.DmgTwice` |
| 21 | `static:OptionalAttackCost` |
| 18 | `static:CanAttackDefender` |
| 17 | `static:Panharmonicon` |
| 16 | `replacement:DamageDone.DBReplace` |
| 15 | `replacement:Moved.ETBTapped` |
| 14 | `static:CantAttackUnless` |
| 13 | `replacement:Moved.Exile` |
| 13 | `static-param:Continuous.CanBlockAmount` |
| 13 | `static:CantTarget` |
| 13 | `valid:Sliver` |
| 12 | `static-param:Continuous.AddType` |
| 12 | `static:CantAttack,CantBlock,CantBeActivated` |
| 12 | `static:CantBeActivated` |
| 10 | `replacement:AddCounter.AddOneMoreCounters` |
| 10 | `replacement:Moved.DBTap` |
| 9 | `static:AssignCombatDamageAsUnblocked` |
| 9 | `static:IgnoreLandWalk` |
| 8 | `replacement:DamageDone.Counters` |
| 8 | `valid:Attached` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 4536 | `(trigger)` | `trigger:Attacks` 957, `trigger:Phase` 788, `trigger:DamageDone` 543 |
| 992 | `Mana` | `api:Mana` 992 |
| 929 | `(static)` | `static:ReduceCost` 223, `static:CantBlockBy` 167, `static:AlternativeCost` 65 |
| 648 | `(expr)` | `expr:DealDamage.NumDmg` 200, `expr:Token.TokenAmount` 109, `expr:GainLife.LifeAmount` 104 |
| 531 | `(static-param)` | `static-param:Continuous.AffectedDefined` 184, `static-param:Continuous.AddKeyword` 127, `static-param:Continuous.IsPresent` 44 |
| 482 | `(valid)` | `valid:nonBlack` 36, `valid:StrictlyOther` 30, `valid:wasDealtDamageThisTurn` 22 |
| 428 | `Effect` | `api:Effect` 428 |
| 391 | `(targets)` | `targets:none` 199, `targets:many` 187, `targets:Counter.TargetType.Activated` 5 |
| 332 | `(replacement)` | `replacement:DamageDone.Prevent` 34, `replacement:Untap` 23, `replacement:Moved.LandTapped` 22 |
| 225 | `Dig` | `api:Dig` 225 |
| 219 | `Animate` | `api:Animate` 219 |
| 204 | `(zone)` | `zone:ChangeZone.Origin.Graveyard` 201, `zone:Counter.Destination.TopOfLibrary` 2, `zone:ChangeZone.Origin.Exile` 1 |
| 182 | `(defined)` | `defined:PutCounter.Targeted` 27, `defined:Draw.TriggeredCardController` 23, `defined:PutCounter.You` 18 |
| 160 | `Regenerate` | `api:Regenerate` 160 |
| 149 | `Scry` | `api:Scry` 149 |
| 123 | `ChangeZoneAll` | `api:ChangeZoneAll` 123 |
| 116 | `(trigger-valid)` | `trigger-valid:Card.Self+kicked` 24, `trigger-valid:Creature.DamagedBy` 7, `trigger-valid:Creature.YouCtrl+!token` 5 |
| 93 | `(pump-param)` | `pump-param:KW.HIDDEN CARDNAME can't block.` 20, `pump-param:KW.HIDDEN CARDNAME's power and toughness are switched` 10, `pump-param:KW.HIDDEN CARDNAME must be blocked if able.` 8 |
| 88 | `(prompt)` | `prompt:after-draw` 83, `prompt:after-sacrifice` 3, `prompt:after-changezone` 1 |
| 85 | `Surveil` | `api:Surveil` 85 |
| 82 | `Counter` | `param:Counter.UnlessCost` 67, `param:Counter.TargetValidTargeting` 13, `param:Counter.ConditionCheckSVar` 1 |
| 81 | `(trigger-param)` | `trigger-param:ChangesZone.CheckSVar` 27, `trigger-param:ChangesZone.IsPresent` 20, `trigger-param:ChangesZone.ActivationLimit` 7 |
| 81 | `PreventDamage` | `api:PreventDamage` 81 |
| 76 | `GainControl` | `api:GainControl` 76 |
| 74 | `CopyPermanent` | `api:CopyPermanent` 74 |
| 66 | `DelayedTrigger` | `api:DelayedTrigger` 66 |
| 64 | `RepeatEach` | `api:RepeatEach` 64 |
| 61 | `ChangeZone` | `param:ChangeZone.Duration` 46, `param:ChangeZone.Shuffle` 3, `param:ChangeZone.PlayerTurn` 2 |
| 61 | `Pump` | `param:Pump.ActivationZone` 18, `param:Pump.SorcerySpeed` 14, `param:Pump.Duration` 10 |
| 58 | `Discard` | `param:Discard.Mode` 42, `param:Discard.SorcerySpeed` 10, `param:Discard.PlayerTurn` 3 |
| 54 | `AnimateAll` | `api:AnimateAll` 54 |
| 53 | `(token-owner)` | `token-owner:TargetedController` 28, `token-owner:TriggeredCardController` 20, `token-owner:Player` 3 |
| 52 | `SetState` | `api:SetState` 52 |
| 50 | `Draw` | `param:Draw.ValidTgts` 17, `param:Draw.CheckSVar` 6, `param:Draw.ReduceCost` 6 |
| 44 | `(token-param)` | `token-param:AtEOT` 12, `token-param:ActivationZone` 7, `token-param:AttachedTo` 5 |
| 42 | `CopySpellAbility` | `api:CopySpellAbility` 42 |
| 42 | `Proliferate` | `api:Proliferate` 42 |
| 41 | `ImmediateTrigger` | `api:ImmediateTrigger` 41 |
| 37 | `DealDamage` | `param:DealDamage.ReplaceDyingDefined` 15, `param:DealDamage.ActivationZone` 5, `param:DealDamage.DamageSource` 2 |
| 34 | `Branch` | `api:Branch` 34 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 3425 have a spec parser, 3109 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1251 | `Enchant` | `keyword:Enchant.selector` 18 |
| 656 | 620 | `Equip` | `keyword:Equip.selector` 19, `keyword:Equip.cost` 10, `keyword:Equip.reducecost` 7 |
| 479 | 226 | `etbCounter` | `keyword:etbCounter.count` 168, `keyword:etbCounter.condition` 84, `keyword:etbCounter.type` 1 |
| 306 | 306 | `Cycling` |  |
| 241 | 239 | `Kicker` | `keyword:Kicker.cost:unknown:Forage` 1, `keyword:Kicker.cost:unknown:XMin1` 1 |
| 218 | 212 | `Flashback` | `keyword:Flashback.field:extra` 6, `keyword:Flashback.cost:unknown:XMin1` 1 |
| 106 | 106 | `TypeCycling` |  |
| 58 | 58 | `Unearth` |  |
| 40 | 40 | `Buyback` |  |
| 33 | 32 | `Escape` | `keyword:Escape.escape:exileAmount` 1 |
| 19 | 19 | `Multikicker` |  |

15202 further `K:` lines (242 keyword names) have no spec parser yet.

### Top 25 keyword names without a spec parser

| Lines | Keyword |
|---:|---|
| 3351 | `Flying` |
| 1056 | `Trample` |
| 770 | `Vigilance` |
| 696 | `Haste` |
| 645 | `Flash` |
| 451 | `Reach` |
| 431 | `Menace` |
| 430 | `ETBReplacement` |
| 396 | `First Strike` |
| 393 | `Lifelink` |
| 359 | `Deathtouch` |
| 313 | `Defender` |
| 248 | `Chapter` |
| 225 | `Ward` |
| 193 | `Crew` |
| 153 | `Morph` |
| 133 | `Double Strike` |
| 133 | `Landwalk` |
| 132 | `Devoid` |
| 114 | `Indestructible` |
| 110 | `Hexproof` |
| 107 | `Prowess` |
| 106 | `Convoke` |
| 80 | `Cumulative upkeep` |
| 79 | `Affinity` |

