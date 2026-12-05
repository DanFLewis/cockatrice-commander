Generated 2026-12-05 from commander-rules 83e1c01cf (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 11781 (33.2%)
- Partly automated (something automated, something blocked): 2997 (8.4%)
- Manual (nothing automated, something blocked): 20693 (58.3%)
- Files: 34482, faces: 35471
- Faces with anything automated: 12198 (34.4%)
- Faces with no abilities, statics or replacements: 2475 (7.0%)
- Faces with abilities, all automated: 9306 (26.2%)
- Faces vetoed by a static or replacement: 5289 (14.9%)
- Abilities supported: 11870 / 36319 (32.7%)
- Spell abilities (SP$) supported: 2618 / 7774 (33.7%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 1949 | `targets:none` |
| 1417 | `static-param:Continuous.AffectedDefined` |
| 1127 | `static-param:Continuous.AddKeyword` |
| 1023 | `targets:many` |
| 532 | `static:ReduceCost` |
| 467 | `expr:DealDamage.NumDmg` |
| 425 | `api:DelayedTrigger` |
| 396 | `static:count` |
| 376 | `api:TargetOnly` |
| 373 | `param:Effect.ReplacementEffects` |
| 343 | `param:ChangeZone.ChangeType` |
| 337 | `static-param:Continuous.AddAbility` |
| 323 | `expr:Draw.NumCards` |
| 315 | `trigger-param:Phase.CheckSVar` |
| 313 | `static-param:Continuous.Condition` |
| 312 | `trigger-zone:Origin.Battlefield` |
| 309 | `prompt:after-draw` |
| 293 | `expr:Token.TokenAmount` |
| 291 | `trigger-zone:Destination.Any` |
| 289 | `static-param:Continuous.AddType` |
| 276 | `api:RepeatEach` |
| 274 | `expr:GainLife.LifeAmount` |
| 272 | `api:ChooseCard` |
| 272 | `api:Play` |
| 272 | `param:Pump.Duration` |

## Sole blockers

10057 faces have exactly one blocking reason (fixing it automates the face); 13633 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 151 | `targets:many` |
| 62 | `api:DelayedTrigger` |
| 61 | `param:Counter.UnlessCost` |
| 60 | `expr:DealDamage.NumDmg` |
| 58 | `api:RepeatEach` |
| 42 | `param:Discard.Mode` |
| 33 | `prompt:after-draw` |
| 32 | `api:Mana` |
| 30 | `expr:Token.TokenAmount` |
| 27 | `expr:Draw.NumCards` |
| 27 | `expr:GainLife.LifeAmount` |
| 27 | `token-owner:TargetedController` |
| 24 | `static:mode.Continuous` |
| 23 | `valid:nonBlack` |
| 18 | `api:Repeat` |
| 18 | `param:DealDamage.ReplaceDyingDefined` |
| 17 | `defined:PutCounter.Targeted` |
| 17 | `grants:Triggers` |
| 16 | `api:Amass` |
| 16 | `api:PermanentCreature` |
| 15 | `api:Branch` |
| 15 | `api:CopySpellAbility` |
| 15 | `defined:DealDamage.TargetedController` |
| 15 | `defined:LoseLife.TargetedController` |
| 15 | `valid:cmcLEX` |
| 14 | `api:RollDice` |
| 13 | `api:Fog` |
| 13 | `api:GenericChoice` |
| 13 | `api:Protection` |
| 13 | `expr:Dig.DigNum` |
| 13 | `param:Draw.ValidTgts` |
| 13 | `targets:none` |
| 12 | `api:AddTurn` |
| 12 | `api:Play` |
| 12 | `expr:DamageAll.NumDmg` |
| 12 | `valid:Player` |
| 10 | `api:ChangeTargets` |
| 10 | `api:Clash` |
| 10 | `api:RingTemptsYou` |
| 10 | `api:Vote` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 277 | `targets:none` |
| 115 | `api:ImmediateTrigger` |
| 106 | `trigger:TurnFaceUp` |
| 92 | `expr:Token.TokenAmount` |
| 88 | `api:DelayedTrigger` |
| 86 | `prompt:after-draw` |
| 82 | `trigger:SetInMotion` |
| 77 | `expr:DealDamage.NumDmg` |
| 73 | `trigger:Sacrificed` |
| 66 | `targets:many` |
| 64 | `expr:GainLife.LifeAmount` |
| 63 | `api:Mana` |
| 61 | `trigger-param:Phase.CheckSVar` |
| 59 | `valid:StrictlyOther` |
| 57 | `trigger:Blocks` |
| 55 | `mana-cost:1 T` |
| 55 | `param:SubAbility` |
| 54 | `param:ChangeZone.Duration` |
| 53 | `api:Play` |
| 49 | `param:Sacrifice.SacValid-missing` |
| 47 | `api:CopySpellAbility` |
| 45 | `trigger:CrankContraption` |
| 44 | `param:ChangeZone.ShuffleNonMandatory` |
| 43 | `defined:PutCounter.You` |
| 43 | `trigger:TapsForMana` |
| 41 | `expr:Draw.NumCards` |
| 41 | `trigger-param:Drawn.Number` |
| 40 | `api:Branch` |
| 40 | `trigger-valid:Card.Self+kicked` |
| 39 | `api:RepeatEach` |
| 37 | `trigger-param:SpellCast.ActivatorThisTurnCast` |
| 37 | `valid:Player` |
| 36 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 36 | `static:mode.Continuous` |
| 36 | `trigger-param:ChangesZone.CheckSVar` |
| 35 | `trigger:DamageDealtOnce` |
| 32 | `api:GenericChoice` |
| 32 | `param:Pump.ActivationLimit` |
| 32 | `trigger:Mutates` |
| 31 | `api:FlipCoin` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 285 | `static:ReduceCost` |
| 101 | `replacement:Moved.LandTapped` |
| 91 | `static:AlternativeCost` |
| 81 | `static:CantBlockBy` |
| 52 | `static:CantAttack` |
| 50 | `static-param:Continuous.AddAbility` |
| 45 | `static:RaiseCost` |
| 43 | `replacement:DamageDone.Prevent` |
| 43 | `replacement:Moved.DBTap` |
| 37 | `static:CantAttack,CantBlock` |
| 36 | `static-param:Continuous.AddTrigger` |
| 33 | `static:CantBeCast` |
| 31 | `replacement:Untap` |
| 31 | `static:CastWithFlash` |
| 23 | `static:Panharmonicon` |
| 22 | `static:OptionalAttackCost` |
| 21 | `replacement:DamageDone.DmgTwice` |
| 19 | `static:CanAttackDefender` |
| 16 | `replacement:DamageDone.DBReplace` |
| 16 | `replacement:Moved.ETBTapped` |
| 15 | `static:CantBeActivated` |
| 15 | `static:CantTarget` |
| 13 | `static:CantAttack,CantBlock,CantBeActivated` |
| 13 | `valid:Sliver` |
| 12 | `replacement:AddCounter.AddOneMoreCounters` |
| 12 | `static:AssignCombatDamageAsUnblocked` |
| 12 | `static:CantAttackUnless` |
| 12 | `static:CantBlock` |
| 11 | `static-param:Continuous.AddType` |
| 11 | `static-param:Continuous.Condition` |
| 10 | `static-param:Continuous.AffectedDefined` |
| 10 | `static:CombatDamageToughness` |
| 10 | `static:IgnoreLandWalk` |
| 9 | `replacement:DamageDone.Counters` |
| 8 | `replacement:Moved.DBExile` |
| 8 | `replacement:Moved.Exile` |
| 8 | `static:UntapOtherPlayer` |
| 7 | `replacement:CreateToken.DBReplace` |
| 7 | `replacement:CreateToken.TokenReplace` |
| 7 | `replacement:DamageDone.DBRemoveCounters` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 1028 | `(static)` | `static:ReduceCost` 285, `static:AlternativeCost` 91, `static:CantBlockBy` 81 |
| 977 | `(trigger)` | `trigger:TurnFaceUp` 106, `trigger:SetInMotion` 82, `trigger:Sacrificed` 73 |
| 874 | `(valid)` | `valid:StrictlyOther` 60, `valid:Player` 49, `valid:nonBlack` 40 |
| 665 | `(expr)` | `expr:DealDamage.NumDmg` 137, `expr:Token.TokenAmount` 122, `expr:GainLife.LifeAmount` 91 |
| 534 | `(defined)` | `defined:PutCounter.You` 48, `defined:PutCounter.Targeted` 40, `defined:ChangeZone.TriggeredNewCardLKICopy` 31 |
| 512 | `(targets)` | `targets:none` 290, `targets:many` 217, `targets:Counter.TargetType.Activated` 5 |
| 484 | `(replacement)` | `replacement:Moved.LandTapped` 101, `replacement:DamageDone.Prevent` 43, `replacement:Moved.DBTap` 43 |
| 463 | `(trigger-param)` | `trigger-param:Phase.CheckSVar` 61, `trigger-param:Drawn.Number` 41, `trigger-param:SpellCast.ActivatorThisTurnCast` 37 |
| 316 | `(trigger-valid)` | `trigger-valid:Card.Self+kicked` 40, `trigger-valid:Card.AttachedBy` 13, `trigger-valid:Card.EquippedBy` 12 |
| 282 | `ChangeZone` | `param:ChangeZone.Duration` 54, `param:ChangeZone.ShuffleNonMandatory` 44, `param:ChangeZone.SorcerySpeed` 20 |
| 254 | `(mana-cost)` | `mana-cost:1 T` 55, `mana-cost:T Sac<1/CARDNAME>` 25, `mana-cost:1` 13 |
| 176 | `(pump-param)` | `pump-param:KW.HIDDEN CARDNAME can't block.` 45, `pump-param:KW.HIDDEN CARDNAME's power and toughness are switched` 20, `pump-param:KW.Fear` 16 |
| 160 | `Pump` | `param:Pump.ActivationLimit` 32, `param:Pump.SorcerySpeed` 29, `param:Pump.ActivationZone` 22 |
| 150 | `DelayedTrigger` | `api:DelayedTrigger` 150 |
| 145 | `(static-param)` | `static-param:Continuous.AddAbility` 50, `static-param:Continuous.AddTrigger` 36, `static-param:Continuous.AddType` 11 |
| 128 | `(prompt)` | `prompt:after-draw` 119, `prompt:after-changezone` 4, `prompt:after-sacrifice` 3 |
| 121 | `(unless)` | `unless:cost:Discard<1/Card>` 14, `unless:payer:TriggeredActivator` 8, `unless:cost:Return<1/Land.nonLair/non-Lair land>` 5 |
| 119 | `ImmediateTrigger` | `api:ImmediateTrigger` 119 |
| 97 | `RepeatEach` | `api:RepeatEach` 97 |
| 96 | `Counter` | `param:Counter.UnlessCost` 80, `param:Counter.TargetValidTargeting` 14, `param:Counter.ConditionCheckSVar` 1 |
| 95 | `Mana` | `api:Mana` 95 |
| 86 | `(token-param)` | `token-param:AtEOT` 15, `token-param:TokenAttacking` 14, `token-param:SorcerySpeed` 13 |
| 79 | `Discard` | `param:Discard.Mode` 62, `param:Discard.SorcerySpeed` 11, `param:Discard.PlayerTurn` 3 |
| 77 | `Draw` | `param:Draw.ValidTgts` 25, `param:Draw.ReduceCost` 8, `param:Draw.CheckSVar` 7 |
| 66 | `(duration)` | `duration:UntilTheEndOfYourNextTurn` 26, `duration:GainControl` 12, `duration:UntilHostLeavesPlayOrEOT` 7 |
| 65 | `(token-owner)` | `token-owner:TargetedController` 31, `token-owner:TriggeredCardController` 25, `token-owner:Player` 5 |
| 65 | `Play` | `api:Play` 65 |
| 62 | `CopySpellAbility` | `api:CopySpellAbility` 62 |
| 61 | `DealDamage` | `param:DealDamage.ReplaceDyingDefined` 18, `param:DealDamage.DamageSource` 11, `param:DealDamage.ActivationZone` 6 |
| 60 | `Sacrifice` | `param:Sacrifice.SacValid-missing` 49, `param:Sacrifice.SacMessage` 4, `param:Sacrifice.ConditionNotPresent` 2 |
| 59 | `(animate)` | `animate:colors` 28, `animate:remove-types` 25, `animate:half-pt` 6 |
| 56 | `PutCounter` | `param:PutCounter.SorcerySpeed` 23, `param:PutCounter.PowerUp` 14, `param:PutCounter.Exhaust` 9 |
| 55 | `Branch` | `api:Branch` 55 |
| 55 | `SubAbility` | `param:SubAbility` 55 |
| 50 | `Effect` | `param:Effect.ForgetOnCast` 15, `param:Effect.ReplacementEffects` 9, `param:Effect.TgtZone` 4 |
| 45 | `GenericChoice` | `api:GenericChoice` 45 |
| 41 | `RollDice` | `api:RollDice` 41 |
| 39 | `FlipCoin` | `api:FlipCoin` 39 |
| 39 | `MakeCard` | `api:MakeCard` 39 |
| 38 | `Protection` | `api:Protection` 38 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 3580 have a spec parser, 3253 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1251 | `Enchant` | `keyword:Enchant.selector` 18 |
| 656 | 620 | `Equip` | `keyword:Equip.selector` 19, `keyword:Equip.cost` 10, `keyword:Equip.reducecost` 7 |
| 479 | 226 | `etbCounter` | `keyword:etbCounter.count` 168, `keyword:etbCounter.condition` 84, `keyword:etbCounter.type` 1 |
| 430 | 144 | `ETBReplacement` | `keyword:ETBReplacement.etbchoose:choose:color-shape` 6, `keyword:ETBReplacement.etbchoose:choose:type-Land` 2, `keyword:ETBReplacement.etbchoose:choose:type-shape` 2, `keyword:ETBReplacement.etbchoose:choose:type-Planeswalker` 1 |
| 306 | 306 | `Cycling` |  |
| 241 | 239 | `Kicker` | `keyword:Kicker.cost:unknown:Forage` 1, `keyword:Kicker.cost:unknown:XMin1` 1 |
| 218 | 212 | `Flashback` | `keyword:Flashback.field:extra` 6, `keyword:Flashback.cost:unknown:XMin1` 1 |
| 106 | 106 | `TypeCycling` |  |
| 58 | 58 | `Unearth` |  |
| 40 | 40 | `Buyback` |  |
| 33 | 32 | `Escape` | `keyword:Escape.escape:exileAmount` 1 |
| 19 | 19 | `Multikicker` |  |

14772 further `K:` lines (241 keyword names) have no spec parser yet.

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

