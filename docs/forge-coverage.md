Generated 2026-12-05 from commander-rules 94695b0cc (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 9282 (26.2%)
- Partly automated (something automated, something blocked): 2373 (6.7%)
- Manual (nothing automated, something blocked): 23816 (67.1%)
- Files: 34482, faces: 35471
- Faces with anything automated: 9075 (25.6%)
- Faces with no abilities, statics or replacements: 2475 (7.0%)
- Faces with abilities, all automated: 6807 (19.2%)
- Faces vetoed by a static or replacement: 6047 (17.0%)
- Abilities supported: 8734 / 36319 (24.0%)
- Spell abilities (SP$) supported: 2246 / 7774 (28.9%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 4306 | `targets:none` |
| 2085 | `api:Mana` |
| 1651 | `param:Pump.Defined` |
| 1537 | `static-param:Continuous.AddKeyword` |
| 1509 | `static-param:Continuous.AffectedDefined` |
| 1023 | `targets:many` |
| 1006 | `param:Effect.RememberObjects` |
| 797 | `dig:reveal` |
| 700 | `param:ChangeZone.Defined` |
| 624 | `expr:DealDamage.NumDmg` |
| 532 | `static:ReduceCost` |
| 522 | `dig:destination` |
| 509 | `param:ChangeZone.ChangeType` |
| 495 | `param:ChangeZone.Hidden` |
| 484 | `expr:Dig.ChangeNum` |
| 439 | `param:Effect.ExileOnMoved` |
| 428 | `expr:Pump.NumAtt` |
| 427 | `api:DelayedTrigger` |
| 427 | `expr:Token.TokenAmount` |
| 409 | `static:count` |
| 386 | `param:Effect.ReplacementEffects` |
| 381 | `param:Effect.ForgetOnMoved` |
| 378 | `expr:Draw.NumCards` |
| 376 | `api:TargetOnly` |
| 368 | `param:Dig.RememberChanged` |

## Sole blockers

9785 faces have exactly one blocking reason (fixing it automates the face); 16404 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 133 | `targets:many` |
| 74 | `expr:DealDamage.NumDmg` |
| 70 | `expr:Token.TokenAmount` |
| 58 | `api:DelayedTrigger` |
| 57 | `param:Counter.UnlessCost` |
| 48 | `api:RepeatEach` |
| 37 | `param:Discard.Mode` |
| 31 | `expr:DamageAll.NumDmg` |
| 30 | `api:Mana` |
| 30 | `expr:Draw.NumCards` |
| 30 | `expr:GainLife.LifeAmount` |
| 28 | `prompt:after-draw` |
| 27 | `token-owner:TargetedController` |
| 23 | `valid:nonBlack` |
| 20 | `expr:Pump.NumAtt` |
| 20 | `static:mode.Continuous` |
| 19 | `api:CopySpellAbility` |
| 18 | `api:Repeat` |
| 18 | `zone:ChangeZone.ChangeNum` |
| 17 | `grants:Triggers` |
| 17 | `param:DealDamage.ReplaceDyingDefined` |
| 16 | `api:Amass` |
| 16 | `defined:PutCounter.Targeted` |
| 15 | `api:Branch` |
| 15 | `api:PermanentCreature` |
| 15 | `defined:DealDamage.TargetedController` |
| 15 | `defined:LoseLife.TargetedController` |
| 14 | `api:DigUntil` |
| 14 | `api:RollDice` |
| 13 | `api:Fog` |
| 13 | `api:GenericChoice` |
| 13 | `api:Protection` |
| 13 | `valid:cmcLEX` |
| 12 | `api:AddTurn` |
| 11 | `param:Draw.ValidTgts` |
| 10 | `api:ChangeTargets` |
| 10 | `api:RingTemptsYou` |
| 10 | `api:Vote` |
| 10 | `expr:LoseLife.LifeAmount` |
| 10 | `valid:MultiColor` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 1130 | `api:Mana` |
| 235 | `targets:none` |
| 110 | `expr:Token.TokenAmount` |
| 108 | `api:ImmediateTrigger` |
| 102 | `trigger:TurnFaceUp` |
| 97 | `expr:DealDamage.NumDmg` |
| 82 | `trigger:SetInMotion` |
| 75 | `prompt:after-draw` |
| 68 | `trigger:Sacrificed` |
| 64 | `api:DelayedTrigger` |
| 64 | `expr:GainLife.LifeAmount` |
| 60 | `targets:many` |
| 55 | `valid:StrictlyOther` |
| 54 | `trigger:Discarded` |
| 53 | `trigger-param:Phase.CheckSVar` |
| 49 | `param:ChangeZone.Duration` |
| 46 | `api:CopySpellAbility` |
| 45 | `trigger:CrankContraption` |
| 44 | `trigger:Blocks` |
| 43 | `expr:Draw.NumCards` |
| 42 | `api:Play` |
| 40 | `trigger:TapsForMana` |
| 38 | `api:Branch` |
| 37 | `param:ChangeZone.ShuffleNonMandatory` |
| 36 | `trigger-valid:Card.Self+kicked` |
| 35 | `valid:Player` |
| 34 | `defined:PutCounter.You` |
| 34 | `trigger-param:ChangesZone.CheckSVar` |
| 33 | `api:RepeatEach` |
| 33 | `trigger-param:Drawn.Number` |
| 32 | `expr:PutCounter.CounterNum` |
| 32 | `trigger:DamageDealtOnce` |
| 32 | `trigger:Mutates` |
| 30 | `api:GenericChoice` |
| 30 | `trigger:UnlockDoor` |
| 29 | `api:FlipCoin` |
| 29 | `expr:Pump.NumAtt` |
| 29 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 29 | `trigger-param:SpellCast.ActivatorThisTurnCast` |
| 29 | `trigger:Specializes` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 268 | `static:ReduceCost` |
| 216 | `static-param:Continuous.AffectedDefined` |
| 79 | `static:AlternativeCost` |
| 76 | `static:CantBlockBy` |
| 48 | `static-param:Continuous.AddAbility` |
| 47 | `static:CantAttack` |
| 45 | `static-param:Continuous.Condition` |
| 42 | `static:RaiseCost` |
| 41 | `replacement:DamageDone.Prevent` |
| 36 | `static-param:Continuous.AddTrigger` |
| 32 | `static:CantBeCast` |
| 29 | `replacement:Untap` |
| 29 | `static:CastWithFlash` |
| 28 | `static:CantAttack,CantBlock` |
| 24 | `replacement:Moved.LandTapped` |
| 22 | `static:OptionalAttackCost` |
| 21 | `replacement:DamageDone.DmgTwice` |
| 21 | `static:Panharmonicon` |
| 17 | `static:CanAttackDefender` |
| 16 | `replacement:DamageDone.DBReplace` |
| 16 | `replacement:Moved.ETBTapped` |
| 15 | `static-param:Continuous.CanBlockAmount` |
| 14 | `static-param:Continuous.AddKeyword` |
| 14 | `static-param:Continuous.AddType` |
| 14 | `static:CantBeActivated` |
| 14 | `static:CantTarget` |
| 13 | `static:CantAttack,CantBlock,CantBeActivated` |
| 13 | `valid:Sliver` |
| 12 | `static:CantAttackUnless` |
| 11 | `static:CantBlock` |
| 10 | `replacement:AddCounter.AddOneMoreCounters` |
| 10 | `replacement:Moved.DBTap` |
| 10 | `static:AssignCombatDamageAsUnblocked` |
| 10 | `valid:Attached` |
| 9 | `count:CardCounters` |
| 9 | `replacement:DamageDone.Counters` |
| 9 | `static:IgnoreLandWalk` |
| 7 | `replacement:CreateToken.TokenReplace` |
| 7 | `replacement:DamageDone.DBRemoveCounters` |
| 7 | `replacement:Moved.DBExile` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 1160 | `Mana` | `api:Mana` 1160 |
| 974 | `(trigger)` | `trigger:TurnFaceUp` 102, `trigger:SetInMotion` 82, `trigger:Sacrificed` 68 |
| 900 | `(static)` | `static:ReduceCost` 268, `static:AlternativeCost` 79, `static:CantBlockBy` 76 |
| 817 | `(valid)` | `valid:StrictlyOther` 56, `valid:Player` 44, `valid:nonBlack` 40 |
| 781 | `(expr)` | `expr:Token.TokenAmount` 180, `expr:DealDamage.NumDmg` 171, `expr:GainLife.LifeAmount` 94 |
| 436 | `(targets)` | `targets:none` 238, `targets:many` 193, `targets:Counter.TargetType.Activated` 5 |
| 419 | `(static-param)` | `static-param:Continuous.AffectedDefined` 216, `static-param:Continuous.AddAbility` 48, `static-param:Continuous.Condition` 45 |
| 389 | `(trigger-param)` | `trigger-param:Phase.CheckSVar` 53, `trigger-param:ChangesZone.CheckSVar` 34, `trigger-param:Drawn.Number` 33 |
| 380 | `(defined)` | `defined:PutCounter.You` 39, `defined:PutCounter.Targeted` 37, `defined:Draw.TriggeredCardController` 23 |
| 344 | `(replacement)` | `replacement:DamageDone.Prevent` 41, `replacement:Untap` 29, `replacement:Moved.LandTapped` 24 |
| 258 | `(trigger-valid)` | `trigger-valid:Card.Self+kicked` 36, `trigger-valid:Creature.DamagedBy` 10, `trigger-valid:Card.Historic` 9 |
| 243 | `ChangeZone` | `param:ChangeZone.Duration` 49, `param:ChangeZone.ShuffleNonMandatory` 37, `param:ChangeZone.SorcerySpeed` 18 |
| 122 | `DelayedTrigger` | `api:DelayedTrigger` 122 |
| 115 | `(pump-param)` | `pump-param:KW.HIDDEN CARDNAME can't block.` 33, `pump-param:KW.HIDDEN CARDNAME's power and toughness are switched` 10, `pump-param:KW.Fear` 9 |
| 112 | `(prompt)` | `prompt:after-draw` 103, `prompt:after-changezone` 4, `prompt:after-sacrifice` 3 |
| 112 | `ImmediateTrigger` | `api:ImmediateTrigger` 112 |
| 91 | `Counter` | `param:Counter.UnlessCost` 75, `param:Counter.TargetValidTargeting` 14, `param:Counter.ConditionCheckSVar` 1 |
| 81 | `RepeatEach` | `api:RepeatEach` 81 |
| 72 | `(token-param)` | `token-param:AtEOT` 14, `token-param:TokenAttacking` 13, `token-param:ActivationZone` 7 |
| 70 | `Discard` | `param:Discard.Mode` 54, `param:Discard.SorcerySpeed` 10, `param:Discard.PlayerTurn` 3 |
| 69 | `Pump` | `param:Pump.ActivationZone` 19, `param:Pump.SorcerySpeed` 15, `param:Pump.Duration` 12 |
| 66 | `Draw` | `param:Draw.ValidTgts` 22, `param:Draw.ReduceCost` 7, `param:Draw.CheckSVar` 6 |
| 65 | `CopySpellAbility` | `api:CopySpellAbility` 65 |
| 60 | `(token-owner)` | `token-owner:TargetedController` 31, `token-owner:TriggeredCardController` 21, `token-owner:Player` 4 |
| 53 | `Branch` | `api:Branch` 53 |
| 51 | `DealDamage` | `param:DealDamage.ReplaceDyingDefined` 17, `param:DealDamage.DamageSource` 10, `param:DealDamage.ActivationZone` 5 |
| 51 | `Play` | `api:Play` 51 |
| 43 | `GenericChoice` | `api:GenericChoice` 43 |
| 42 | `(count)` | `count:CardCounters` 9, `count:Targeted` 3, `count:YourLifeTotal` 3 |
| 40 | `(zone)` | `zone:ChangeZone.ChangeNum` 27, `zone:ChangeZone.Origin.All` 5, `zone:ChangeZone.Destination.Graveyard` 3 |
| 40 | `PutCounter` | `param:PutCounter.PowerUp` 12, `param:PutCounter.SorcerySpeed` 11, `param:PutCounter.Exhaust` 7 |
| 39 | `DigUntil` | `api:DigUntil` 39 |
| 39 | `RollDice` | `api:RollDice` 39 |
| 37 | `FlipCoin` | `api:FlipCoin` 37 |
| 36 | `Protection` | `api:Protection` 36 |
| 35 | `MakeCard` | `api:MakeCard` 35 |
| 34 | `(animate)` | `animate:remove-types` 17, `animate:colors` 11, `animate:half-pt` 6 |
| 34 | `(grants)` | `grants:Triggers` 21, `grants:Abilities` 9, `grants:staticAbilities` 4 |
| 34 | `Amass` | `api:Amass` 34 |
| 32 | `Effect` | `param:Effect.ForgetOnCast` 13, `param:Effect.ReplacementEffects` 9, `param:Effect.RememberObjects` 4 |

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
| 999 | `Moved` |
| 220 | `DamageDone` |
| 158 | `Untap` |
| 119 | `Counter` |
| 39 | `Draw` |
| 36 | `AddCounter` |
| 34 | `CreateToken` |
| 21 | `BeginPhase` |
| 21 | `GainLife` |
| 20 | `GameLoss` |
| 18 | `ProduceMana` |
| 8 | `LifeReduced` |
| 8 | `TurnFaceUp` |
| 6 | `Destroy` |
| 5 | `BeginTurn` |
| 5 | `GameWin` |
| 5 | `LoseMana` |
| 4 | `RollDice` |
| 4 | `Transform` |
| 3 | `Attached` |
| 2 | `DrawCards` |
| 2 | `Explore` |
| 2 | `Mill` |
| 2 | `Planeswalk` |
| 2 | `RemoveCounter` |

