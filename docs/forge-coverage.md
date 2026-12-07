Generated 2026-12-06 from commander-rules 090babf8a (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 17399 (49.1%)
- Partly automated (something automated, something blocked): 3107 (8.8%)
- Manual (nothing automated, something blocked): 14965 (42.2%)
- Files: 34482, faces: 35471
- Faces with anything automated: 17846 (50.3%)
- Faces with no abilities, statics or replacements: 2475 (7.0%)
- Faces with abilities, all automated: 14924 (42.1%)
- Faces vetoed by a static or replacement: 3743 (10.6%)
- Abilities supported: 18257 / 36319 (50.3%)
- Spell abilities (SP$) supported: 3654 / 7774 (47.0%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 394 | `targets:none` |
| 313 | `static:count` |
| 288 | `expr:DealDamage.NumDmg` |
| 261 | `valid:Player` |
| 252 | `targets:many` |
| 251 | `static-param:Continuous.AddTrigger` |
| 242 | `param:ChangeZone.ChangeType` |
| 212 | `attach:not-a-spell` |
| 207 | `param:ChangeZone.DefinedPlayer` |
| 203 | `replacement:remembered` |
| 194 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 187 | `static-param:Continuous.AddKeyword` |
| 183 | `static-param:Continuous.SetPower` |
| 183 | `static-param:Continuous.SetToughness` |
| 180 | `static-param:Continuous.AddSVar` |
| 176 | `param:ChangeZone.Chooser` |
| 172 | `api:MakeCard` |
| 172 | `defined:PutCounter.You` |
| 168 | `animate:remove-types` |
| 168 | `param:ChangeZone.Hidden` |
| 164 | `animate:colors` |
| 161 | `static-param:Continuous.EffectZone` |
| 160 | `param:DealDamage.DamageSource` |
| 158 | `expr:Token.TokenAmount` |
| 158 | `trigger:ChaosEnsues` |

## Sole blockers

8592 faces have exactly one blocking reason (fixing it automates the face); 9480 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 70 | `targets:many` |
| 34 | `expr:DealDamage.NumDmg` |
| 29 | `targets:Fight.count` |
| 24 | `pump-param:KW.HIDDEN This card doesn't untap during your next untap step.` |
| 22 | `expr:Draw.NumCards` |
| 22 | `expr:Token.TokenAmount` |
| 22 | `param:DealDamage.ReplaceDyingDefined` |
| 22 | `param:Draw.ValidTgts` |
| 20 | `api:AddTurn` |
| 19 | `api:PermanentCreature` |
| 19 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 18 | `api:Repeat` |
| 18 | `api:RollDice` |
| 17 | `api:GenericChoice` |
| 16 | `expr:GainLife.LifeAmount` |
| 15 | `grants:Abilities` |
| 14 | `static:mode.Continuous` |
| 14 | `valid:cmcLEX` |
| 13 | `api:Fog` |
| 13 | `api:Learn` |
| 13 | `unless:cost:X` |
| 12 | `api:RingTemptsYou` |
| 12 | `api:Vote` |
| 12 | `param:ChangeZone.WithCountersType` |
| 12 | `param:DestroyAll.RememberDestroyed` |
| 12 | `param:PutCounter.DividedAsYouChoose` |
| 12 | `unless:cost:Y` |
| 11 | `api:Clash` |
| 11 | `api:EachDamage` |
| 11 | `api:ExchangeControl` |
| 11 | `api:TwoPiles` |
| 11 | `expr:Sacrifice.Amount` |
| 11 | `param:Branch.BranchConditionSVar` |
| 11 | `targets:none` |
| 11 | `valid:Player` |
| 10 | `api:Empower` |
| 10 | `expr:PutCounter.CounterNum` |
| 10 | `param:ChangeZone.DefinedPlayer` |
| 10 | `token-param:AtEOT` |
| 10 | `unless:cost:Discard<1/Card>` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 82 | `trigger:SetInMotion` |
| 69 | `defined:PutCounter.You` |
| 62 | `expr:Token.TokenAmount` |
| 62 | `param:ChangeZone.Duration` |
| 62 | `trigger-param:SpellCast.TargetsValid` |
| 54 | `trigger-param:Drawn.Number` |
| 53 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 51 | `expr:DealDamage.NumDmg` |
| 51 | `trigger-param:Phase.CheckSVar` |
| 45 | `api:GenericChoice` |
| 45 | `trigger:CrankContraption` |
| 42 | `animate:colors` |
| 42 | `animate:remove-types` |
| 42 | `valid:Player` |
| 41 | `api:MakeCard` |
| 40 | `api:FlipCoin` |
| 40 | `trigger:DamageDealtOnce` |
| 37 | `expr:PutCounter.CounterNum` |
| 36 | `attach:not-a-spell` |
| 35 | `trigger:Specializes` |
| 33 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 33 | `expr:Draw.NumCards` |
| 33 | `expr:GainLife.LifeAmount` |
| 33 | `trigger:CounterAddedOnce` |
| 32 | `api:RollDice` |
| 32 | `trigger:Mutates` |
| 31 | `trigger-zone:TriggerZones.Graveyard` |
| 30 | `api:TapOrUntap` |
| 30 | `defined:Discard.TriggeredTarget` |
| 30 | `defined:Pump.TriggeredAttackerLKICopy` |
| 30 | `trigger-param:Attacks.NoResolvingCheck` |
| 30 | `trigger:UnlockDoor` |
| 29 | `api:AlterAttribute` |
| 29 | `api:Connive` |
| 29 | `api:Debuff` |
| 29 | `trigger-param:Phase.WerewolfUntransformCondition` |
| 28 | `pump-param:KW.HIDDEN This card doesn't untap during your next untap step.` |
| 28 | `trigger-param:Phase.WerewolfTransformCondition` |
| 27 | `trigger:AbilityCast` |
| 27 | `trigger:Always` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 76 | `static-param:Continuous.AddTrigger` |
| 52 | `static:CantBlockBy` |
| 47 | `static:CantAttack` |
| 43 | `static:CantBeCast` |
| 38 | `static:CastWithFlash` |
| 38 | `static:ReduceCost:amount:X` |
| 37 | `static:ReduceCost:cond:ValidTarget` |
| 28 | `static:ReduceCost:cond:IsPresent` |
| 26 | `static-param:Continuous.AddAbility.Pump` |
| 25 | `static-param:Continuous.GainControl` |
| 25 | `static:CantAttack,CantBlock` |
| 23 | `static:OptionalAttackCost` |
| 22 | `replacement:DamageDone.DmgTwice` |
| 22 | `static-param:Continuous.AddAbility.DealDamage` |
| 21 | `replacement:DamageDone.Prevent` |
| 21 | `replacement:Moved.ETBTapped` |
| 21 | `static:Panharmonicon` |
| 19 | `static-param:Continuous.CanBlockAmount` |
| 19 | `static:CantBeActivated` |
| 19 | `static:CantTarget` |
| 18 | `replacement:DamageDone.DBReplace` |
| 18 | `static:CanAttackDefender` |
| 17 | `static:ReduceCost:cond:CheckSVar` |
| 15 | `static-param:Continuous.AffectedDefined` |
| 15 | `static:CombatDamageToughness` |
| 15 | `static:mode.CantBeActivated` |
| 15 | `valid:equipped` |
| 12 | `static-param:Continuous.AddStaticAbility` |
| 12 | `static:AssignCombatDamageAsUnblocked` |
| 11 | `static-param:Continuous.EffectZone` |
| 11 | `static-param:Continuous.RemoveLandTypes` |
| 11 | `static:CantBlock` |
| 10 | `replacement:DamageDone.Counters` |
| 10 | `replacement:Moved.Exile` |
| 10 | `static:AlternativeCost:param:CheckSecondSVar` |
| 10 | `static:IgnoreLandWalk` |
| 10 | `static:RaiseCost:cond:ValidTarget` |
| 10 | `valid:Attached` |
| 10 | `valid:You` |
| 10 | `zone:Continuous.AffectedZone.Graveyard` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 793 | `(static)` | `static:CantBlockBy` 52, `static:CantAttack` 47, `static:CantBeCast` 43 |
| 686 | `(trigger)` | `trigger:SetInMotion` 82, `trigger:CrankContraption` 45, `trigger:DamageDealtOnce` 41 |
| 673 | `(valid)` | `valid:Player` 54, `valid:cmcLEX` 31, `valid:wasDealtDamageThisTurn` 25 |
| 576 | `(trigger-param)` | `trigger-param:SpellCast.TargetsValid` 62, `trigger-param:Drawn.Number` 54, `trigger-param:Phase.CheckSVar` 51 |
| 545 | `(expr)` | `expr:DealDamage.NumDmg` 85, `expr:Token.TokenAmount` 84, `expr:Draw.NumCards` 55 |
| 498 | `(defined)` | `defined:PutCounter.You` 74, `defined:ChangeZone.TriggeredNewCardLKICopy` 33, `defined:Discard.TriggeredTarget` 31 |
| 364 | `(static-param)` | `static-param:Continuous.AddTrigger` 76, `static-param:Continuous.AddAbility.Pump` 26, `static-param:Continuous.GainControl` 25 |
| 344 | `ChangeZone` | `param:ChangeZone.Duration` 62, `param:ChangeZone.DefinedPlayer` 26, `param:ChangeZone.WithCountersType` 24 |
| 321 | `(replacement)` | `replacement:DamageDone.DmgTwice` 22, `replacement:DamageDone.Prevent` 21, `replacement:Moved.ETBTapped` 21 |
| 296 | `(pump-param)` | `pump-param:KW.HIDDEN CARDNAME can't block.` 72, `pump-param:KW.HIDDEN This card doesn't untap during your next untap step.` 52, `pump-param:KW.HIDDEN CARDNAME's power and toughness are switched` 23 |
| 288 | `(trigger-valid)` | `trigger-valid:Card.AttachedBy` 22, `trigger-valid:Card.Self+IsSaddled` 20, `trigger-valid:Card.EquippedBy` 16 |
| 178 | `(unless)` | `unless:cost:X` 20, `unless:cost:Discard<1/Card>` 17, `unless:cost:Y` 16 |
| 161 | `(targets)` | `targets:many` 94, `targets:Fight.count` 36, `targets:none` 24 |
| 114 | `(mana-cost)` | `mana-cost:SubCounter<X/STORAGE>` 12, `mana-cost:tapXType<1/Creature>` 8, `mana-cost:SubCounter<1/CHARGE>` 7 |
| 110 | `Pump` | `param:Pump.Duration` 19, `param:Pump.KWChoice` 19, `param:Pump.AtEOT` 17 |
| 109 | `(animate)` | `animate:remove-types` 48, `animate:colors` 47, `animate:half-pt` 9 |
| 105 | `(token-param)` | `token-param:AtEOT` 25, `token-param:ActivationZone` 21, `token-param:RememberTokens` 17 |
| 102 | `Draw` | `param:Draw.ValidTgts` 37, `param:Draw.ConditionCheckSVar` 11, `param:Draw.ReduceCost` 9 |
| 93 | `PutCounter` | `param:PutCounter.DividedAsYouChoose` 27, `param:PutCounter.PowerUp` 19, `param:PutCounter.Exhaust` 10 |
| 83 | `DealDamage` | `param:DealDamage.ReplaceDyingDefined` 23, `param:DealDamage.DamageSource` 20, `param:DealDamage.ConditionCheckSVar` 5 |
| 62 | `GenericChoice` | `api:GenericChoice` 62 |
| 54 | `(zone)` | `zone:Continuous.AffectedZone.Graveyard` 10, `zone:Continuous.AffectedZone.All` 8, `zone:ChangeZone.Origin.Stack` 5 |
| 50 | `MakeCard` | `api:MakeCard` 50 |
| 50 | `RollDice` | `api:RollDice` 50 |
| 48 | `FlipCoin` | `api:FlipCoin` 48 |
| 45 | `Dig` | `param:Dig.ValidTgts` 17, `param:Dig.Tapped` 9, `param:Dig.Choser` 2 |
| 44 | `(trigger-zone)` | `trigger-zone:TriggerZones.Graveyard` 31, `trigger-zone:TriggerZones.Command` 9, `trigger-zone:Destination.Ante` 4 |
| 43 | `Discard` | `param:Discard.UnlessType` 11, `param:Discard.RevealNumber` 9, `param:Discard.AnyNumber` 6 |
| 41 | `(repeat)` | `repeat:DealDamage.NumDmg.expr` 7, `repeat:LoseLife.LifeAmount.expr` 7, `repeat:Sacrifice.Amount.expr` 3 |
| 40 | `(count)` | `count:AffectedX` 9, `count:ValidExile` 5, `count:Devotion` 3 |
| 40 | `(token-owner)` | `token-owner:TriggeredCardController` 26, `token-owner:Player` 7, `token-owner:TriggeredPlayer` 2 |
| 38 | `TapOrUntap` | `api:TapOrUntap` 38 |
| 36 | `(attach)` | `attach:not-a-spell` 36 |
| 35 | `Debuff` | `api:Debuff` 35 |
| 34 | `AlterAttribute` | `api:AlterAttribute` 34 |
| 32 | `Branch` | `param:Branch.BranchConditionSVar` 26, `param:Branch.ValidTgts` 4, `param:Branch.ActivationLimit` 1 |
| 31 | `Seek` | `api:Seek` 31 |
| 30 | `(grants)` | `grants:Abilities` 21, `grants:staticAbilities` 5, `grants:Replacements` 3 |
| 30 | `(produced)` | `produced:Chosen` 15, `produced:Combo AnyDifferent` 3, `produced:Combo B Chosen` 2 |
| 30 | `Connive` | `api:Connive` 30 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 3604 have a spec parser, 3463 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1263 | `Enchant` | `keyword:Enchant.selector` 6 |
| 656 | 625 | `Equip` | `keyword:Equip.selector` 14, `keyword:Equip.cost` 10, `keyword:Equip.reducecost` 7 |
| 479 | 396 | `etbCounter` | `keyword:etbCounter.condition` 41, `keyword:etbCounter.count` 41, `keyword:etbCounter.type` 1 |
| 430 | 144 | `ETBReplacement` | `keyword:ETBReplacement.etbchoose:choose:color-shape` 6, `keyword:ETBReplacement.etbchoose:choose:type-Land` 2, `keyword:ETBReplacement.etbchoose:choose:type-shape` 2, `keyword:ETBReplacement.etbchoose:choose:type-Planeswalker` 1 |
| 306 | 306 | `Cycling` |  |
| 241 | 239 | `Kicker` | `keyword:Kicker.cost:unknown:Forage` 1, `keyword:Kicker.cost:unknown:XMin1` 1 |
| 218 | 212 | `Flashback` | `keyword:Flashback.field:extra` 6, `keyword:Flashback.cost:unknown:XMin1` 1 |
| 106 | 106 | `TypeCycling` |  |
| 58 | 58 | `Unearth` |  |
| 40 | 40 | `Buyback` |  |
| 33 | 32 | `Escape` | `keyword:Escape.escape:exileAmount` 1 |
| 24 | 23 | `Devour` | `keyword:Devour.count` 1 |
| 19 | 19 | `Multikicker` |  |

14748 further `K:` lines (240 keyword names) have no spec parser yet.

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

