Generated 2026-12-05 from commander-rules 887577e61 (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 13256 (37.4%)
- Partly automated (something automated, something blocked): 3173 (8.9%)
- Manual (nothing automated, something blocked): 19042 (53.7%)
- Files: 34482, faces: 35471
- Faces with anything automated: 13821 (39.0%)
- Faces with no abilities, statics or replacements: 2475 (7.0%)
- Faces with abilities, all automated: 10781 (30.4%)
- Faces vetoed by a static or replacement: 4611 (13.0%)
- Abilities supported: 13433 / 36319 (37.0%)
- Spell abilities (SP$) supported: 2857 / 7774 (36.8%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 1356 | `targets:none` |
| 525 | `static:mode.Continuous` |
| 384 | `expr:DealDamage.NumDmg` |
| 378 | `api:TargetOnly` |
| 344 | `param:ChangeZone.ChangeType` |
| 337 | `static-param:Continuous.AddAbility` |
| 315 | `trigger-param:Phase.CheckSVar` |
| 314 | `static:count` |
| 313 | `static-param:Continuous.Condition` |
| 309 | `prompt:after-draw` |
| 289 | `static-param:Continuous.AddType` |
| 279 | `trigger-param:Phase.IsPresent` |
| 276 | `api:RepeatEach` |
| 275 | `param:Pump.Duration` |
| 274 | `api:ChooseCard` |
| 273 | `api:Play` |
| 270 | `param:ChangeZone.Hidden` |
| 268 | `api:ImmediateTrigger` |
| 268 | `targets:many` |
| 267 | `valid:Player` |
| 252 | `param:Discard.Mode` |
| 251 | `static-param:Continuous.AddTrigger` |
| 237 | `static-param:Continuous.EffectZone` |
| 227 | `param:ChangeZone.DefinedPlayer` |
| 220 | `expr:Token.TokenAmount` |

## Sole blockers

9836 faces have exactly one blocking reason (fixing it automates the face); 12379 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 66 | `targets:many` |
| 63 | `param:Counter.UnlessCost` |
| 61 | `api:RepeatEach` |
| 47 | `expr:DealDamage.NumDmg` |
| 43 | `param:Discard.Mode` |
| 35 | `prompt:after-draw` |
| 27 | `expr:Token.TokenAmount` |
| 27 | `token-owner:TargetedController` |
| 24 | `expr:GainLife.LifeAmount` |
| 24 | `static:mode.Continuous` |
| 23 | `valid:nonBlack` |
| 22 | `expr:Draw.NumCards` |
| 21 | `defined:PutCounter.Targeted` |
| 19 | `param:DealDamage.ReplaceDyingDefined` |
| 18 | `api:Repeat` |
| 18 | `param:Draw.ValidTgts` |
| 17 | `api:Amass` |
| 17 | `grants:Triggers` |
| 16 | `api:PermanentCreature` |
| 16 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 15 | `api:Branch` |
| 15 | `api:CopySpellAbility` |
| 15 | `defined:DealDamage.TargetedController` |
| 15 | `defined:LoseLife.TargetedController` |
| 15 | `valid:cmcLEX` |
| 14 | `api:RollDice` |
| 13 | `api:Fog` |
| 13 | `api:GenericChoice` |
| 13 | `api:Play` |
| 13 | `api:Protection` |
| 13 | `api:TargetOnly` |
| 13 | `expr:Dig.DigNum` |
| 12 | `api:AddTurn` |
| 12 | `expr:DamageAll.NumDmg` |
| 12 | `targets:none` |
| 11 | `grants:Abilities` |
| 11 | `valid:Player` |
| 10 | `api:ChangeTargets` |
| 10 | `api:Clash` |
| 10 | `api:Learn` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 118 | `api:ImmediateTrigger` |
| 107 | `trigger:TurnFaceUp` |
| 90 | `prompt:after-draw` |
| 82 | `trigger:SetInMotion` |
| 80 | `expr:Token.TokenAmount` |
| 76 | `targets:none` |
| 73 | `trigger:Sacrificed` |
| 71 | `valid:StrictlyOther` |
| 70 | `trigger:Blocks` |
| 69 | `param:SubAbility` |
| 67 | `trigger-param:Phase.CheckSVar` |
| 66 | `expr:DealDamage.NumDmg` |
| 59 | `trigger-param:SpellCast.TargetsValid` |
| 57 | `param:ChangeZone.Duration` |
| 56 | `api:Play` |
| 55 | `expr:GainLife.LifeAmount` |
| 53 | `api:CopySpellAbility` |
| 53 | `defined:PutCounter.You` |
| 51 | `param:ChangeZone.ShuffleNonMandatory` |
| 51 | `param:Sacrifice.SacValid-missing` |
| 49 | `param:Pump.ActivationLimit` |
| 45 | `trigger:CrankContraption` |
| 44 | `trigger:TapsForMana` |
| 43 | `trigger-param:Drawn.Number` |
| 43 | `trigger-valid:Card.Self+kicked` |
| 41 | `api:Branch` |
| 40 | `api:RepeatEach` |
| 40 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 39 | `expr:Draw.NumCards` |
| 39 | `trigger-param:ChangesZone.CheckSVar` |
| 39 | `valid:Player` |
| 37 | `static:mode.Continuous` |
| 37 | `trigger:DamageDealtOnce` |
| 35 | `api:FlipCoin` |
| 35 | `expr:PutCounter.CounterNum` |
| 34 | `param:PutCounter.SorcerySpeed` |
| 34 | `trigger-param:Phase.IsPresent` |
| 33 | `api:MakeCard` |
| 32 | `api:GenericChoice` |
| 32 | `trigger:Mutates` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 150 | `static-param:Continuous.AddAbility` |
| 93 | `static:AlternativeCost` |
| 72 | `static:CantBlockBy` |
| 68 | `static-param:Continuous.AddTrigger` |
| 52 | `static:CantAttack` |
| 51 | `static-param:Continuous.Condition` |
| 44 | `replacement:DamageDone.Prevent` |
| 40 | `static:ReduceCost:amount:X` |
| 38 | `static:CantAttack,CantBlock` |
| 36 | `static:CastWithFlash` |
| 35 | `static:CantBeCast` |
| 35 | `static:ReduceCost:cond:ValidTarget` |
| 31 | `replacement:Untap` |
| 29 | `static-param:Continuous.AddType` |
| 25 | `static:ReduceCost:cond:IsPresent` |
| 23 | `static:Panharmonicon` |
| 22 | `static:OptionalAttackCost` |
| 21 | `replacement:DamageDone.DmgTwice` |
| 19 | `static-param:Continuous.CanBlockAmount` |
| 18 | `replacement:Moved.DBTap` |
| 18 | `static-param:Continuous.GainControl` |
| 17 | `replacement:DamageDone.DBReplace` |
| 17 | `replacement:Moved.ETBTapped` |
| 17 | `static:CanAttackDefender` |
| 17 | `valid:token` |
| 16 | `static:CantBeActivated` |
| 15 | `static:CantTarget` |
| 15 | `static:ReduceCost:cond:CheckSVar` |
| 15 | `valid:equipped` |
| 13 | `static:CantAttack,CantBlock,CantBeActivated` |
| 12 | `replacement:AddCounter.AddOneMoreCounters` |
| 12 | `static-param:Continuous.AddStaticAbility` |
| 12 | `static:AssignCombatDamageAsUnblocked` |
| 12 | `static:CantAttackUnless` |
| 12 | `static:CombatDamageToughness` |
| 10 | `replacement:Moved.Exile` |
| 10 | `static:CantBlock` |
| 10 | `static:IgnoreLandWalk` |
| 10 | `valid:Attached` |
| 9 | `replacement:DamageDone.Counters` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 1013 | `(trigger)` | `trigger:TurnFaceUp` 107, `trigger:SetInMotion` 82, `trigger:Blocks` 73 |
| 907 | `(valid)` | `valid:StrictlyOther` 72, `valid:Player` 51, `valid:nonBlack` 42 |
| 873 | `(static)` | `static:AlternativeCost` 93, `static:CantBlockBy` 72, `static:mode.Continuous` 61 |
| 615 | `(expr)` | `expr:DealDamage.NumDmg` 113, `expr:Token.TokenAmount` 107, `expr:GainLife.LifeAmount` 79 |
| 583 | `(defined)` | `defined:PutCounter.You` 58, `defined:PutCounter.Targeted` 46, `defined:ChangeZone.TriggeredNewCardLKICopy` 31 |
| 512 | `(trigger-param)` | `trigger-param:Phase.CheckSVar` 67, `trigger-param:SpellCast.TargetsValid` 59, `trigger-param:Drawn.Number` 43 |
| 397 | `(static-param)` | `static-param:Continuous.AddAbility` 150, `static-param:Continuous.AddTrigger` 68, `static-param:Continuous.Condition` 51 |
| 372 | `(replacement)` | `replacement:DamageDone.Prevent` 44, `replacement:Untap` 31, `replacement:DamageDone.DmgTwice` 21 |
| 326 | `(trigger-valid)` | `trigger-valid:Card.Self+kicked` 43, `trigger-valid:Card.AttachedBy` 16, `trigger-valid:Card.Self+IsSaddled` 16 |
| 309 | `ChangeZone` | `param:ChangeZone.Duration` 57, `param:ChangeZone.ShuffleNonMandatory` 51, `param:ChangeZone.SorcerySpeed` 20 |
| 205 | `(pump-param)` | `pump-param:KW.HIDDEN CARDNAME can't block.` 56, `pump-param:KW.HIDDEN CARDNAME's power and toughness are switched` 22, `pump-param:KW.Fear` 17 |
| 199 | `Pump` | `param:Pump.ActivationLimit` 49, `param:Pump.SorcerySpeed` 31, `param:Pump.ActivationZone` 22 |
| 176 | `(targets)` | `targets:none` 88, `targets:many` 83, `targets:Counter.TargetType.Activated` 5 |
| 136 | `(prompt)` | `prompt:after-draw` 125, `prompt:after-changezone` 5, `prompt:after-sacrifice` 3 |
| 127 | `(unless)` | `unless:cost:Discard<1/Card>` 14, `unless:payer:TriggeredActivator` 8, `unless:payer:TargetedController` 6 |
| 122 | `ImmediateTrigger` | `api:ImmediateTrigger` 122 |
| 104 | `(mana-cost)` | `mana-cost:SubCounter<X/STORAGE>` 12, `mana-cost:tapXType<1/Creature>` 7, `mana-cost:SubCounter<1/CHARGE>` 6 |
| 101 | `RepeatEach` | `api:RepeatEach` 101 |
| 100 | `Counter` | `param:Counter.UnlessCost` 84, `param:Counter.TargetValidTargeting` 14, `param:Counter.ConditionCheckSVar` 1 |
| 98 | `PutCounter` | `param:PutCounter.SorcerySpeed` 34, `param:PutCounter.DividedAsYouChoose` 21, `param:PutCounter.PowerUp` 15 |
| 96 | `(token-param)` | `token-param:SorcerySpeed` 19, `token-param:AtEOT` 16, `token-param:TokenAttacking` 14 |
| 90 | `Discard` | `param:Discard.Mode` 68, `param:Discard.SorcerySpeed` 11, `param:Discard.RememberDiscarded` 5 |
| 86 | `Draw` | `param:Draw.ValidTgts` 30, `param:Draw.ReduceCost` 8, `param:Draw.CheckSVar` 7 |
| 69 | `Play` | `api:Play` 69 |
| 69 | `SubAbility` | `param:SubAbility` 69 |
| 68 | `(token-owner)` | `token-owner:TargetedController` 31, `token-owner:TriggeredCardController` 26, `token-owner:Player` 6 |
| 68 | `CopySpellAbility` | `api:CopySpellAbility` 68 |
| 68 | `DealDamage` | `param:DealDamage.ReplaceDyingDefined` 20, `param:DealDamage.DamageSource` 11, `param:DealDamage.ActivationZone` 6 |
| 68 | `Sacrifice` | `param:Sacrifice.SacValid-missing` 51, `param:Sacrifice.SacMessage` 6, `param:Sacrifice.RememberSacrificed` 4 |
| 67 | `(animate)` | `animate:colors` 31, `animate:remove-types` 27, `animate:half-pt` 6 |
| 56 | `Branch` | `api:Branch` 56 |
| 45 | `GenericChoice` | `api:GenericChoice` 45 |
| 43 | `FlipCoin` | `api:FlipCoin` 43 |
| 42 | `MakeCard` | `api:MakeCard` 42 |
| 42 | `RollDice` | `api:RollDice` 42 |
| 41 | `(zone)` | `zone:Continuous.AffectedZone.Graveyard` 9, `zone:ChangeZone.Origin.All` 6, `zone:Continuous.AffectedZone.Hand` 4 |
| 40 | `(grants)` | `grants:Triggers` 23, `grants:Abilities` 11, `grants:staticAbilities` 5 |
| 40 | `Amass` | `api:Amass` 40 |
| 40 | `Protection` | `api:Protection` 40 |
| 36 | `(trigger-zone)` | `trigger-zone:TriggerZones.Graveyard` 20, `trigger-zone:TriggerZones.Command` 7, `trigger-zone:Origin.Graveyard` 4 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 3580 have a spec parser, 3257 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1251 | `Enchant` | `keyword:Enchant.selector` 18 |
| 656 | 624 | `Equip` | `keyword:Equip.selector` 15, `keyword:Equip.cost` 10, `keyword:Equip.reducecost` 7 |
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

