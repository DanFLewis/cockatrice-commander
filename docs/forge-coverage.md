Generated 2026-12-06 from commander-rules 1e55bf60b (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 16379 (46.2%)
- Partly automated (something automated, something blocked): 3131 (8.8%)
- Manual (nothing automated, something blocked): 15961 (45.0%)
- Files: 34482, faces: 35471
- Faces with anything automated: 16857 (47.5%)
- Faces with no abilities, statics or replacements: 2475 (7.0%)
- Faces with abilities, all automated: 13904 (39.2%)
- Faces vetoed by a static or replacement: 4000 (11.3%)
- Abilities supported: 17243 / 36319 (47.5%)
- Spell abilities (SP$) supported: 3455 / 7774 (44.4%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 506 | `static:mode.Continuous` |
| 394 | `targets:none` |
| 362 | `expr:DealDamage.NumDmg` |
| 317 | `static:count` |
| 279 | `trigger-param:Phase.IsPresent` |
| 262 | `valid:Player` |
| 251 | `static-param:Continuous.AddTrigger` |
| 249 | `targets:many` |
| 242 | `param:ChangeZone.ChangeType` |
| 230 | `static-param:Continuous.EffectZone` |
| 212 | `attach:not-a-spell` |
| 207 | `param:ChangeZone.DefinedPlayer` |
| 203 | `expr:Draw.NumCards` |
| 203 | `replacement:remembered` |
| 202 | `param:ChangeZone.GainControl` |
| 196 | `expr:Token.TokenAmount` |
| 194 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 183 | `static-param:Continuous.SetPower` |
| 183 | `static-param:Continuous.SetToughness` |
| 180 | `static-param:Continuous.AddSVar` |
| 178 | `static-param:Continuous.MayPlay` |
| 176 | `param:ChangeZone.Chooser` |
| 172 | `api:MakeCard` |
| 172 | `defined:PutCounter.You` |
| 168 | `animate:remove-types` |

## Sole blockers

8814 faces have exactly one blocking reason (fixing it automates the face); 10278 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 67 | `targets:many` |
| 47 | `expr:DealDamage.NumDmg` |
| 28 | `targets:Fight.count` |
| 25 | `expr:Draw.NumCards` |
| 25 | `expr:Token.TokenAmount` |
| 23 | `pump-param:KW.HIDDEN This card doesn't untap during your next untap step.` |
| 21 | `expr:GainLife.LifeAmount` |
| 20 | `api:AddTurn` |
| 20 | `param:DealDamage.ReplaceDyingDefined` |
| 20 | `param:Draw.ValidTgts` |
| 18 | `api:PermanentCreature` |
| 18 | `api:Repeat` |
| 18 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 17 | `api:GenericChoice` |
| 17 | `api:RollDice` |
| 17 | `static:mode.Continuous` |
| 14 | `grants:Abilities` |
| 13 | `api:Fog` |
| 13 | `expr:Dig.DigNum` |
| 13 | `unless:cost:X` |
| 12 | `api:Vote` |
| 12 | `param:ChangeZone.GainControl` |
| 12 | `param:PutCounter.DividedAsYouChoose` |
| 12 | `unless:cost:Y` |
| 12 | `valid:cmcLEX` |
| 11 | `api:Clash` |
| 11 | `api:EachDamage` |
| 11 | `api:ExchangeControl` |
| 11 | `api:Learn` |
| 11 | `api:RingTemptsYou` |
| 11 | `api:TwoPiles` |
| 11 | `expr:PutCounter.CounterNum` |
| 11 | `param:Branch.BranchConditionSVar` |
| 11 | `param:DestroyAll.RememberDestroyed` |
| 11 | `valid:Player` |
| 10 | `expr:DamageAll.NumDmg` |
| 10 | `param:ChangeZone.DefinedPlayer` |
| 10 | `token-param:AtEOT` |
| 10 | `valid:Green` |
| 9 | `api:Empower` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 82 | `trigger:SetInMotion` |
| 79 | `expr:Token.TokenAmount` |
| 70 | `expr:DealDamage.NumDmg` |
| 68 | `defined:PutCounter.You` |
| 61 | `trigger-param:SpellCast.TargetsValid` |
| 60 | `param:ChangeZone.Duration` |
| 53 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 52 | `trigger-param:Phase.CheckSVar` |
| 51 | `expr:GainLife.LifeAmount` |
| 51 | `trigger-param:Drawn.Number` |
| 49 | `expr:Draw.NumCards` |
| 45 | `api:GenericChoice` |
| 45 | `static:mode.Continuous` |
| 45 | `trigger:CrankContraption` |
| 43 | `trigger-param:ChangesZone.CheckSVar` |
| 42 | `valid:Player` |
| 40 | `api:FlipCoin` |
| 40 | `expr:PutCounter.CounterNum` |
| 40 | `trigger-param:Phase.IsPresent` |
| 39 | `animate:colors` |
| 39 | `trigger:DamageDealtOnce` |
| 38 | `api:MakeCard` |
| 35 | `attach:not-a-spell` |
| 35 | `trigger:Specializes` |
| 33 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 33 | `trigger-param:ChangesZone.IsPresent` |
| 32 | `api:RollDice` |
| 32 | `trigger:CounterAddedOnce` |
| 32 | `trigger:Mutates` |
| 31 | `trigger-zone:TriggerZones.Graveyard` |
| 30 | `api:TapOrUntap` |
| 30 | `defined:Pump.TriggeredAttackerLKICopy` |
| 30 | `trigger:UnlockDoor` |
| 29 | `trigger-param:Phase.WerewolfUntransformCondition` |
| 28 | `animate:remove-types` |
| 28 | `api:Debuff` |
| 28 | `trigger-param:Phase.WerewolfTransformCondition` |
| 27 | `api:AlterAttribute` |
| 27 | `api:Connive` |
| 27 | `pump-param:KW.HIDDEN This card doesn't untap during your next untap step.` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 76 | `static-param:Continuous.AddTrigger` |
| 70 | `static:CantBlockBy` |
| 47 | `static:CantAttack` |
| 44 | `static-param:Continuous.AddAbility.Mana` |
| 41 | `static:ReduceCost:amount:X` |
| 38 | `static:CantBeCast` |
| 38 | `static:CastWithFlash` |
| 37 | `static:ReduceCost:cond:ValidTarget` |
| 28 | `static:ReduceCost:cond:IsPresent` |
| 26 | `static:CantAttack,CantBlock` |
| 25 | `static-param:Continuous.AddAbility.Pump` |
| 23 | `static:OptionalAttackCost` |
| 22 | `replacement:DamageDone.DmgTwice` |
| 22 | `replacement:DamageDone.Prevent` |
| 22 | `static-param:Continuous.AddAbility.DealDamage` |
| 22 | `static-param:Continuous.GainControl` |
| 21 | `static:Panharmonicon` |
| 20 | `replacement:Moved.ETBTapped` |
| 19 | `static-param:Continuous.CanBlockAmount` |
| 19 | `static:CantBeActivated` |
| 19 | `static:CantTarget` |
| 18 | `replacement:DamageDone.DBReplace` |
| 18 | `static:CanAttackDefender` |
| 17 | `static:ReduceCost:cond:CheckSVar` |
| 15 | `valid:equipped` |
| 14 | `static:CantBlock` |
| 14 | `static:CombatDamageToughness` |
| 14 | `static:mode.CantBeActivated` |
| 12 | `static-param:Continuous.AddStaticAbility` |
| 12 | `static:AssignCombatDamageAsUnblocked` |
| 11 | `static-param:Continuous.EffectZone` |
| 11 | `static-param:Continuous.RemoveLandTypes` |
| 10 | `replacement:DamageDone.Counters` |
| 10 | `static:AlternativeCost:param:CheckSecondSVar` |
| 10 | `static:IgnoreLandWalk` |
| 10 | `valid:Attached` |
| 10 | `valid:You` |
| 10 | `zone:Continuous.AffectedZone.Graveyard` |
| 9 | `replacement:CreateToken.DBReplace` |
| 9 | `replacement:DamageDone.DBRemoveCounters` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 839 | `(static)` | `static:CantBlockBy` 70, `static:mode.Continuous` 62, `static:CantAttack` 47 |
| 833 | `(valid)` | `valid:Player` 54, `valid:Green` 36, `valid:Black` 28 |
| 672 | `(trigger)` | `trigger:SetInMotion` 82, `trigger:CrankContraption` 45, `trigger:DamageDealtOnce` 40 |
| 666 | `(expr)` | `expr:DealDamage.NumDmg` 117, `expr:Token.TokenAmount` 104, `expr:Draw.NumCards` 74 |
| 610 | `(trigger-param)` | `trigger-param:SpellCast.TargetsValid` 61, `trigger-param:Phase.CheckSVar` 52, `trigger-param:Drawn.Number` 51 |
| 480 | `(defined)` | `defined:PutCounter.You` 73, `defined:ChangeZone.TriggeredNewCardLKICopy` 33, `defined:Pump.TriggeredAttackerLKICopy` 31 |
| 377 | `(static-param)` | `static-param:Continuous.AddTrigger` 76, `static-param:Continuous.AddAbility.Mana` 44, `static-param:Continuous.AddAbility.Pump` 25 |
| 333 | `ChangeZone` | `param:ChangeZone.Duration` 60, `param:ChangeZone.DefinedPlayer` 26, `param:ChangeZone.GainControl` 21 |
| 322 | `(replacement)` | `replacement:DamageDone.DmgTwice` 22, `replacement:DamageDone.Prevent` 22, `replacement:Moved.ETBTapped` 20 |
| 285 | `(pump-param)` | `pump-param:KW.HIDDEN CARDNAME can't block.` 71, `pump-param:KW.HIDDEN This card doesn't untap during your next untap step.` 50, `pump-param:KW.HIDDEN CARDNAME's power and toughness are switched` 23 |
| 281 | `(trigger-valid)` | `trigger-valid:Card.AttachedBy` 21, `trigger-valid:Card.Self+IsSaddled` 19, `trigger-valid:Card.EquippedBy` 15 |
| 175 | `(unless)` | `unless:cost:X` 20, `unless:cost:Discard<1/Card>` 16, `unless:cost:Y` 16 |
| 153 | `(targets)` | `targets:many` 90, `targets:Fight.count` 35, `targets:none` 21 |
| 112 | `(mana-cost)` | `mana-cost:SubCounter<X/STORAGE>` 12, `mana-cost:tapXType<1/Creature>` 8, `mana-cost:SubCounter<1/CHARGE>` 7 |
| 106 | `Pump` | `param:Pump.Duration` 19, `param:Pump.KWChoice` 19, `param:Pump.AtEOT` 15 |
| 104 | `(token-param)` | `token-param:AtEOT` 25, `token-param:ActivationZone` 21, `token-param:RememberTokens` 17 |
| 96 | `Draw` | `param:Draw.ValidTgts` 34, `param:Draw.ConditionCheckSVar` 11, `param:Draw.ReduceCost` 9 |
| 90 | `(animate)` | `animate:colors` 44, `animate:remove-types` 34, `animate:half-pt` 8 |
| 89 | `PutCounter` | `param:PutCounter.DividedAsYouChoose` 26, `param:PutCounter.PowerUp` 17, `param:PutCounter.Exhaust` 10 |
| 75 | `DealDamage` | `param:DealDamage.ReplaceDyingDefined` 21, `param:DealDamage.DamageSource` 17, `param:DealDamage.ConditionCheckSVar` 5 |
| 62 | `GenericChoice` | `api:GenericChoice` 62 |
| 61 | `(zone)` | `zone:Continuous.AffectedZone.Graveyard` 10, `zone:ChangeZone.Origin.All` 8, `zone:Continuous.AffectedZone.All` 7 |
| 49 | `RollDice` | `api:RollDice` 49 |
| 48 | `FlipCoin` | `api:FlipCoin` 48 |
| 47 | `MakeCard` | `api:MakeCard` 47 |
| 44 | `(trigger-zone)` | `trigger-zone:TriggerZones.Graveyard` 31, `trigger-zone:TriggerZones.Command` 9, `trigger-zone:Destination.Ante` 4 |
| 42 | `Discard` | `param:Discard.UnlessType` 11, `param:Discard.RevealNumber` 9, `param:Discard.AnyNumber` 6 |
| 41 | `(repeat)` | `repeat:DealDamage.NumDmg.expr` 7, `repeat:LoseLife.LifeAmount.expr` 7, `repeat:Sacrifice.Amount.expr` 3 |
| 40 | `(token-owner)` | `token-owner:TriggeredCardController` 26, `token-owner:Player` 7, `token-owner:TriggeredPlayer` 2 |
| 38 | `(count)` | `count:AffectedX` 7, `count:ValidExile` 5, `count:Devotion` 3 |
| 38 | `TapOrUntap` | `api:TapOrUntap` 38 |
| 35 | `(attach)` | `attach:not-a-spell` 35 |
| 34 | `Branch` | `param:Branch.BranchConditionSVar` 28, `param:Branch.ValidTgts` 4, `param:Branch.ActivationLimit` 1 |
| 33 | `Debuff` | `api:Debuff` 33 |
| 33 | `Sacrifice` | `param:Sacrifice.RememberSacrificed` 14, `param:Sacrifice.SacMessage` 8, `param:Sacrifice.ChangeNum` 2 |
| 32 | `AlterAttribute` | `api:AlterAttribute` 32 |
| 31 | `Dig` | `param:Dig.ValidTgts` 13, `param:Dig.Tapped` 7, `param:Dig.Choser` 2 |
| 30 | `(produced)` | `produced:Chosen` 15, `produced:Combo AnyDifferent` 3, `produced:Combo B Chosen` 2 |
| 29 | `Seek` | `api:Seek` 29 |
| 28 | `(grants)` | `grants:Abilities` 20, `grants:staticAbilities` 5, `grants:Replacements` 3 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 3580 have a spec parser, 3429 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1253 | `Enchant` | `keyword:Enchant.selector` 16 |
| 656 | 625 | `Equip` | `keyword:Equip.selector` 14, `keyword:Equip.cost` 10, `keyword:Equip.reducecost` 7 |
| 479 | 395 | `etbCounter` | `keyword:etbCounter.count` 42, `keyword:etbCounter.condition` 41, `keyword:etbCounter.type` 1 |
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

