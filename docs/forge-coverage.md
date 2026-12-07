Generated 2026-12-06 from commander-rules unknown (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 18806 (53.0%)
- Partly automated (something automated, something blocked): 2997 (8.4%)
- Manual (nothing automated, something blocked): 13668 (38.5%)
- Files: 34482, faces: 35471
- Faces with anything automated: 19144 (54.0%)
- Faces with no abilities, statics or replacements: 2474 (7.0%)
- Faces with abilities, all automated: 16332 (46.0%)
- Faces vetoed by a static or replacement: 3192 (9.0%)
- Abilities supported: 19728 / 36369 (54.2%)
- Spell abilities (SP$) supported: 3975 / 7774 (51.1%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 397 | `targets:none` |
| 316 | `static:count` |
| 243 | `param:ChangeZone.ChangeType` |
| 212 | `attach:not-a-spell` |
| 207 | `param:ChangeZone.DefinedPlayer` |
| 204 | `replacement:remembered` |
| 198 | `valid:Player` |
| 194 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 188 | `expr:DealDamage.NumDmg` |
| 183 | `static-param:Continuous.SetPower` |
| 183 | `static-param:Continuous.SetToughness` |
| 177 | `param:ChangeZone.Chooser` |
| 174 | `api:MakeCard` |
| 169 | `param:ChangeZone.Hidden` |
| 164 | `static-param:Continuous.EffectZone` |
| 158 | `trigger:ChaosEnsues` |
| 154 | `param:Play.nothing-remembered` |
| 151 | `static-param:Continuous.AddTrigger` |
| 149 | `static-param:Continuous.AddKeyword` |
| 145 | `static-param:Continuous.AddSVar` |
| 144 | `expr:Token.TokenAmount` |
| 142 | `expr:Draw.NumCards` |
| 139 | `expr:Pump.NumAtt` |
| 139 | `trigger-param:Phase.IsPresent` |
| 136 | `param:Draw.ConditionPresent` |

## Sole blockers

7907 faces have exactly one blocking reason (fixing it automates the face); 8758 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 35 | `expr:DealDamage.NumDmg` |
| 35 | `targets:Fight.count` |
| 25 | `expr:Draw.NumCards` |
| 25 | `pump-param:KW.HIDDEN This card doesn't untap during your next untap step.` |
| 24 | `param:DealDamage.ReplaceDyingDefined` |
| 22 | `expr:Token.TokenAmount` |
| 21 | `api:AddTurn` |
| 20 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 19 | `api:PermanentCreature` |
| 19 | `targets:many` |
| 18 | `api:Repeat` |
| 18 | `api:RollDice` |
| 17 | `grants:Abilities` |
| 16 | `expr:GainLife.LifeAmount` |
| 15 | `defined:LoseLife.Targeted` |
| 15 | `param:DestroyAll.RememberDestroyed` |
| 15 | `valid:cmcLEX` |
| 14 | `static:mode.Continuous` |
| 13 | `api:Clash` |
| 13 | `api:Fog` |
| 13 | `api:Learn` |
| 12 | `api:EachDamage` |
| 12 | `api:RingTemptsYou` |
| 12 | `api:Vote` |
| 12 | `param:ChangeZone.WithCountersType` |
| 12 | `param:PutCounter.DividedAsYouChoose` |
| 12 | `targets:none` |
| 11 | `api:ExchangeControl` |
| 11 | `api:TwoPiles` |
| 11 | `expr:Sacrifice.Amount` |
| 11 | `unless:cost:Discard<1/Card>` |
| 10 | `api:Empower` |
| 10 | `param:Branch.BranchConditionSVar` |
| 10 | `param:ChangeZone.DefinedPlayer` |
| 10 | `param:RemoveAllAbilities` |
| 9 | `api:MakeCard` |
| 9 | `defined:DealDamage.Targeted` |
| 9 | `expr:DamageAll.NumDmg` |
| 9 | `expr:Pump.NumAtt` |
| 9 | `expr:PutCounter.CounterNum` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 82 | `trigger:SetInMotion` |
| 62 | `trigger-param:SpellCast.TargetsValid` |
| 59 | `expr:Token.TokenAmount` |
| 57 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 52 | `trigger-param:Phase.CheckSVar` |
| 46 | `expr:DealDamage.NumDmg` |
| 45 | `trigger:CrankContraption` |
| 44 | `api:MakeCard` |
| 43 | `attach:not-a-spell` |
| 43 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 41 | `api:FlipCoin` |
| 38 | `trigger:Always` |
| 36 | `expr:PutCounter.CounterNum` |
| 35 | `defined:Pump.TriggeredAttackerLKICopy` |
| 35 | `trigger:CounterAddedOnce` |
| 35 | `trigger:Specializes` |
| 33 | `api:Connive` |
| 32 | `api:RollDice` |
| 32 | `defined:Discard.TriggeredTarget` |
| 32 | `trigger:Mutates` |
| 31 | `api:Debuff` |
| 31 | `api:TapOrUntap` |
| 31 | `expr:Draw.NumCards` |
| 30 | `api:AlterAttribute` |
| 30 | `trigger:UnlockDoor` |
| 29 | `trigger-param:Phase.WerewolfTransformCondition` |
| 29 | `trigger-param:Phase.WerewolfUntransformCondition` |
| 28 | `pump-param:KW.HIDDEN This card doesn't untap during your next untap step.` |
| 28 | `trigger:AbilityCast` |
| 27 | `api:Seek` |
| 27 | `expr:GainLife.LifeAmount` |
| 27 | `param:SubAbility` |
| 27 | `trigger:Transformed` |
| 25 | `trigger-param:ChangesZoneAll.ActivationLimit` |
| 23 | `trigger:Exploited` |
| 22 | `expr:Pump.NumAtt` |
| 22 | `trigger-param:ChangesZone.OptionalDecider` |
| 22 | `trigger:AttackersDeclaredOneTarget` |
| 22 | `valid:ControlledBy TriggeredDefendingPlayer` |
| 22 | `valid:ControlledBy TriggeredTarget` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 49 | `static-param:Continuous.AffectedDefined` |
| 31 | `static-param:Continuous.AddTrigger` |
| 26 | `static-param:Continuous.AddAbility.Pump` |
| 26 | `static-param:Continuous.GainControl` |
| 26 | `static:ReduceCost:amount:X` |
| 23 | `replacement:DamageDone.DmgTwice` |
| 23 | `static:OptionalAttackCost` |
| 22 | `replacement:Moved.ETBTapped` |
| 22 | `static-param:Continuous.AddAbility.DealDamage` |
| 21 | `replacement:DamageDone.Prevent` |
| 21 | `static:CantBlockBy` |
| 20 | `static-param:Continuous.CanBlockAmount` |
| 18 | `replacement:DamageDone.DBReplace` |
| 17 | `valid:equipped` |
| 15 | `static-param:Continuous.AddSVar` |
| 15 | `static:CombatDamageToughness` |
| 13 | `static:CantAttack,CantBlock` |
| 12 | `static-param:Continuous.AddStaticAbility` |
| 12 | `static-param:Continuous.EffectZone` |
| 12 | `static-param:Continuous.RemoveLandTypes` |
| 12 | `static:AssignCombatDamageAsUnblocked` |
| 12 | `static:CantAttack` |
| 10 | `replacement:DamageDone.Counters` |
| 10 | `replacement:DamageDone.DBRemoveCounters` |
| 10 | `replacement:Moved.Exile` |
| 10 | `static:IgnoreLandWalk` |
| 10 | `static:Panharmonicon` |
| 10 | `valid:Attached` |
| 10 | `valid:You` |
| 10 | `zone:Continuous.AffectedZone.Graveyard` |
| 9 | `count:AffectedX` |
| 9 | `replacement:CreateToken.DBReplace` |
| 9 | `replacement:Untap` |
| 9 | `static-param:Continuous.SetColor` |
| 9 | `type:ChosenType` |
| 8 | `replacement:Moved.DBExile` |
| 8 | `static-param:Continuous.AddHiddenKeyword` |
| 8 | `static-param:Continuous.Condition` |
| 8 | `zone:Continuous.AffectedZone.All` |
| 7 | `replacement:CreateToken.TokenReplace` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 677 | `(trigger)` | `trigger:SetInMotion` 82, `trigger:CrankContraption` 45, `trigger:Always` 38 |
| 643 | `(valid)` | `valid:cmcLEX` 32, `valid:wasDealtDamageThisTurn` 25, `valid:ControlledBy TriggeredDefendingPlayer` 22 |
| 543 | `(expr)` | `expr:DealDamage.NumDmg` 81, `expr:Token.TokenAmount` 81, `expr:Draw.NumCards` 56 |
| 507 | `(defined)` | `defined:ChangeZone.TriggeredNewCardLKICopy` 43, `defined:Pump.TriggeredAttackerLKICopy` 36, `defined:Discard.TriggeredTarget` 33 |
| 499 | `(trigger-param)` | `trigger-param:SpellCast.TargetsValid` 62, `trigger-param:Phase.CheckSVar` 52, `trigger-param:Phase.WerewolfTransformCondition` 29 |
| 481 | `(static)` | `static:ReduceCost:amount:X` 26, `static:OptionalAttackCost` 23, `static:CantBlockBy` 21 |
| 387 | `(static-param)` | `static-param:Continuous.AffectedDefined` 49, `static-param:Continuous.AddTrigger` 31, `static-param:Continuous.AddAbility.Pump` 26 |
| 328 | `(replacement)` | `replacement:DamageDone.DmgTwice` 23, `replacement:Moved.ETBTapped` 22, `replacement:DamageDone.Prevent` 21 |
| 310 | `(pump-param)` | `pump-param:KW.HIDDEN CARDNAME can't block.` 77, `pump-param:KW.HIDDEN This card doesn't untap during your next untap step.` 53, `pump-param:KW.HIDDEN CARDNAME's power and toughness are switched` 23 |
| 301 | `ChangeZone` | `param:ChangeZone.DefinedPlayer` 26, `param:ChangeZone.WithCountersType` 25, `param:ChangeZone.Shuffle` 19 |
| 227 | `(trigger-valid)` | `trigger-valid:Card.Self+IsSaddled` 20, `trigger-valid:Creature.DamagedBy` 14, `trigger-valid:Card.Self+wasCastByYou` 13 |
| 153 | `(unless)` | `unless:cost:Discard<1/Card>` 19, `unless:payer:Player` 6, `unless:cost:Return<1/Land.nonLair/non-Lair land>` 5 |
| 122 | `(mana-cost)` | `mana-cost:SubCounter<X/STORAGE>` 12, `mana-cost:tapXType<1/Creature>` 8, `mana-cost:SubCounter<1/CHARGE>` 7 |
| 107 | `Pump` | `param:Pump.Duration` 20, `param:Pump.KWChoice` 20, `param:Pump.AtEOT` 18 |
| 105 | `(targets)` | `targets:Fight.count` 43, `targets:many` 27, `targets:none` 27 |
| 93 | `PutCounter` | `param:PutCounter.DividedAsYouChoose` 27, `param:PutCounter.PowerUp` 19, `param:PutCounter.Exhaust` 11 |
| 75 | `(token-param)` | `token-param:ActivationZone` 21, `token-param:AttachedTo` 8, `token-param:AtEOT` 6 |
| 73 | `DealDamage` | `param:DealDamage.ReplaceDyingDefined` 25, `param:DealDamage.DamageSource` 11, `param:DealDamage.ConditionCheckSVar` 5 |
| 55 | `Draw` | `param:Draw.ConditionCheckSVar` 11, `param:Draw.CheckSVar` 8, `param:Draw.Activation` 6 |
| 54 | `(zone)` | `zone:Continuous.AffectedZone.Graveyard` 10, `zone:Continuous.AffectedZone.All` 8, `zone:ChangeZone.Origin.Stack` 5 |
| 53 | `MakeCard` | `api:MakeCard` 53 |
| 50 | `RollDice` | `api:RollDice` 50 |
| 49 | `FlipCoin` | `api:FlipCoin` 49 |
| 47 | `Dig` | `param:Dig.ValidTgts` 18, `param:Dig.Tapped` 10, `param:Dig.Choser` 2 |
| 45 | `(count)` | `count:AffectedX` 9, `count:ValidExile` 5, `count:Devotion` 4 |
| 44 | `Discard` | `param:Discard.UnlessType` 12, `param:Discard.RevealNumber` 9, `param:Discard.AnyNumber` 7 |
| 43 | `(attach)` | `attach:not-a-spell` 43 |
| 42 | `(grants)` | `grants:Abilities` 27, `grants:staticAbilities` 10, `grants:Replacements` 4 |
| 42 | `(repeat)` | `repeat:DealDamage.NumDmg.expr` 7, `repeat:LoseLife.LifeAmount.expr` 7, `repeat:Sacrifice.Amount.expr` 3 |
| 39 | `TapOrUntap` | `api:TapOrUntap` 39 |
| 37 | `Debuff` | `api:Debuff` 37 |
| 35 | `AlterAttribute` | `api:AlterAttribute` 35 |
| 35 | `Connive` | `api:Connive` 35 |
| 35 | `Seek` | `api:Seek` 35 |
| 32 | `AddTurn` | `api:AddTurn` 32 |
| 31 | `(duration)` | `duration:GainControl` 14, `duration:UntilYourNextEndStep` 4, `duration:AsLongAsControl` 3 |
| 31 | `Branch` | `param:Branch.BranchConditionSVar` 25, `param:Branch.ValidTgts` 4, `param:Branch.ActivationLimit` 1 |
| 30 | `(produced)` | `produced:Chosen` 15, `produced:Combo AnyDifferent` 3, `produced:Combo B Chosen` 2 |
| 29 | `Repeat` | `api:Repeat` 29 |
| 28 | `(prompt)` | `prompt:after-changezone` 10, `prompt:after-discard` 5, `prompt:after-sacrifice` 5 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 4068 have a spec parser, 3851 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1263 | `Enchant` | `keyword:Enchant.selector` 6 |
| 656 | 625 | `Equip` | `keyword:Equip.selector` 14, `keyword:Equip.cost` 10, `keyword:Equip.reducecost` 7 |
| 479 | 427 | `etbCounter` | `keyword:etbCounter.count` 39, `keyword:etbCounter.condition` 12, `keyword:etbCounter.type` 1 |
| 430 | 154 | `ETBReplacement` | `keyword:ETBReplacement.etbcopy:shape` 31, `keyword:ETBReplacement.etbcopy:param:AddTypes` 28, `keyword:ETBReplacement.etbcopy:param:AddKeywords` 13, `keyword:ETBReplacement.etbcopy:param:Clone.AddKeywords` 13 |
| 306 | 306 | `Cycling` |  |
| 241 | 239 | `Kicker` | `keyword:Kicker.cost:unknown:Forage` 1, `keyword:Kicker.cost:unknown:XMin1` 1 |
| 218 | 212 | `Flashback` | `keyword:Flashback.field:extra` 6, `keyword:Flashback.cost:unknown:XMin1` 1 |
| 132 | 132 | `Devoid` |  |
| 106 | 106 | `Convoke` |  |
| 106 | 106 | `TypeCycling` |  |
| 79 | 79 | `Affinity` |  |
| 76 | 30 | `Class` | `keyword:Class.level-trigger` 26, `keyword:Class.gated` 10, `keyword:Class.replacement` 6, `keyword:Class.svar-missing` 4 |
| 58 | 58 | `Unearth` |  |
| 40 | 40 | `Buyback` |  |
| 33 | 32 | `Escape` | `keyword:Escape.escape:exileAmount` 1 |
| 24 | 23 | `Devour` | `keyword:Devour.count` 1 |
| 19 | 19 | `Multikicker` |  |

14355 further `K:` lines (236 keyword names) have no spec parser yet.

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

