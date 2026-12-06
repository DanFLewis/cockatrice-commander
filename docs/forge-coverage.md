Generated 2026-12-05 from commander-rules 3d6c9c388 (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 15633 (44.1%)
- Partly automated (something automated, something blocked): 3205 (9.0%)
- Manual (nothing automated, something blocked): 16633 (46.9%)
- Files: 34482, faces: 35471
- Faces with anything automated: 16221 (45.7%)
- Faces with no abilities, statics or replacements: 2475 (7.0%)
- Faces with abilities, all automated: 13158 (37.1%)
- Faces vetoed by a static or replacement: 4134 (11.7%)
- Abilities supported: 16437 / 36319 (45.3%)
- Spell abilities (SP$) supported: 3293 / 7774 (42.4%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 531 | `static:mode.Continuous` |
| 394 | `targets:none` |
| 362 | `expr:DealDamage.NumDmg` |
| 317 | `static:count` |
| 283 | `param:Pump.Duration` |
| 279 | `trigger-param:Phase.IsPresent` |
| 262 | `valid:Player` |
| 251 | `static-param:Continuous.AddTrigger` |
| 243 | `targets:many` |
| 242 | `param:ChangeZone.ChangeType` |
| 230 | `static-param:Continuous.EffectZone` |
| 212 | `attach:not-a-spell` |
| 207 | `param:ChangeZone.DefinedPlayer` |
| 205 | `expr:Draw.NumCards` |
| 203 | `replacement:remembered` |
| 202 | `param:ChangeZone.GainControl` |
| 198 | `expr:Token.TokenAmount` |
| 194 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 183 | `static-param:Continuous.SetPower` |
| 183 | `static-param:Continuous.SetToughness` |
| 180 | `static-param:Continuous.AddSVar` |
| 178 | `static-param:Continuous.MayPlay` |
| 176 | `param:ChangeZone.Chooser` |
| 172 | `api:MakeCard` |
| 172 | `defined:PutCounter.You` |

## Sole blockers

9205 faces have exactly one blocking reason (fixing it automates the face); 10633 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 64 | `targets:many` |
| 47 | `expr:DealDamage.NumDmg` |
| 43 | `param:Discard.Mode` |
| 31 | `valid:nonBlack` |
| 28 | `static:mode.Continuous` |
| 27 | `targets:Fight.count` |
| 24 | `expr:Draw.NumCards` |
| 24 | `expr:Token.TokenAmount` |
| 20 | `param:DealDamage.ReplaceDyingDefined` |
| 20 | `param:Draw.ValidTgts` |
| 19 | `api:AddTurn` |
| 19 | `expr:GainLife.LifeAmount` |
| 18 | `api:Amass` |
| 18 | `api:Repeat` |
| 17 | `api:RollDice` |
| 17 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 16 | `api:PermanentCreature` |
| 15 | `api:GenericChoice` |
| 14 | `api:ChangeTargets` |
| 14 | `grants:Abilities` |
| 13 | `api:Fog` |
| 13 | `api:Protection` |
| 13 | `expr:Dig.DigNum` |
| 13 | `unless:cost:X` |
| 12 | `api:Vote` |
| 12 | `param:ChangeZone.GainControl` |
| 12 | `unless:cost:Y` |
| 11 | `api:EachDamage` |
| 11 | `api:ExchangeControl` |
| 11 | `api:Learn` |
| 11 | `api:RingTemptsYou` |
| 11 | `expr:PutCounter.CounterNum` |
| 11 | `param:Branch.BranchConditionSVar` |
| 11 | `param:PutCounter.DividedAsYouChoose` |
| 11 | `valid:MultiColor` |
| 11 | `valid:Player` |
| 11 | `valid:cmcEQX` |
| 11 | `valid:cmcLEX` |
| 10 | `api:Clash` |
| 10 | `expr:DamageAll.NumDmg` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 82 | `trigger:SetInMotion` |
| 82 | `valid:StrictlyOther` |
| 80 | `expr:Token.TokenAmount` |
| 73 | `param:ChangeZone.ActivationZone` |
| 69 | `expr:DealDamage.NumDmg` |
| 62 | `defined:PutCounter.You` |
| 60 | `trigger-param:SpellCast.TargetsValid` |
| 59 | `param:ChangeZone.Duration` |
| 53 | `expr:GainLife.LifeAmount` |
| 53 | `param:Sacrifice.SacValid-missing` |
| 52 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 52 | `trigger-param:Phase.CheckSVar` |
| 49 | `static:mode.Continuous` |
| 49 | `trigger-param:Drawn.Number` |
| 46 | `expr:Draw.NumCards` |
| 45 | `api:GenericChoice` |
| 45 | `trigger:CrankContraption` |
| 42 | `valid:Player` |
| 41 | `param:SubAbility` |
| 41 | `trigger-param:ChangesZone.CheckSVar` |
| 40 | `api:FlipCoin` |
| 39 | `expr:PutCounter.CounterNum` |
| 38 | `animate:colors` |
| 38 | `api:MakeCard` |
| 38 | `trigger:DamageDealtOnce` |
| 36 | `trigger-param:Phase.IsPresent` |
| 35 | `attach:not-a-spell` |
| 35 | `trigger:Specializes` |
| 33 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 32 | `api:RollDice` |
| 32 | `trigger-param:ChangesZone.IsPresent` |
| 32 | `trigger:CounterAddedOnce` |
| 32 | `trigger:Mutates` |
| 31 | `trigger-zone:TriggerZones.Graveyard` |
| 30 | `api:Protection` |
| 30 | `api:TapOrUntap` |
| 30 | `trigger:UnlockDoor` |
| 29 | `api:Amass` |
| 29 | `api:Explore` |
| 28 | `animate:remove-types` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 75 | `static-param:Continuous.AddTrigger` |
| 75 | `static:CantBlockBy` |
| 54 | `replacement:Untap` |
| 46 | `replacement:DamageDone.Prevent` |
| 46 | `static:CantAttack` |
| 44 | `static-param:Continuous.AddAbility.Mana` |
| 38 | `static:CastWithFlash` |
| 37 | `static:ReduceCost:amount:X` |
| 37 | `static:ReduceCost:cond:ValidTarget` |
| 36 | `static:CantBeCast` |
| 27 | `static:ReduceCost:cond:IsPresent` |
| 26 | `static:CantAttack,CantBlock` |
| 25 | `static-param:Continuous.AddAbility.Pump` |
| 23 | `static:OptionalAttackCost` |
| 21 | `replacement:DamageDone.DmgTwice` |
| 21 | `static-param:Continuous.AddAbility.DealDamage` |
| 21 | `static:Panharmonicon` |
| 20 | `replacement:Moved.ETBTapped` |
| 20 | `static-param:Continuous.GainControl` |
| 19 | `static-param:Continuous.CanBlockAmount` |
| 18 | `replacement:DamageDone.DBReplace` |
| 18 | `static:CanAttackDefender` |
| 18 | `static:CantTarget` |
| 16 | `static:CantBeActivated` |
| 16 | `static:ReduceCost:cond:CheckSVar` |
| 15 | `valid:equipped` |
| 14 | `static:CantBlock` |
| 14 | `static:CombatDamageToughness` |
| 13 | `static:mode.CantBeActivated` |
| 12 | `static-param:Continuous.AddStaticAbility` |
| 12 | `static:AssignCombatDamageAsUnblocked` |
| 11 | `static-param:Continuous.EffectZone` |
| 10 | `replacement:DamageDone.Counters` |
| 10 | `static:AlternativeCost:param:CheckSecondSVar` |
| 10 | `static:IgnoreLandWalk` |
| 10 | `valid:Attached` |
| 10 | `zone:Continuous.AffectedZone.Graveyard` |
| 9 | `replacement:CreateToken.DBReplace` |
| 9 | `replacement:DamageDone.DBRemoveCounters` |
| 9 | `static-param:Continuous.RemoveLandTypes` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 979 | `(valid)` | `valid:StrictlyOther` 83, `valid:Player` 54, `valid:nonBlack` 52 |
| 839 | `(static)` | `static:mode.Continuous` 77, `static:CantBlockBy` 75, `static:CantAttack` 46 |
| 666 | `(trigger)` | `trigger:SetInMotion` 82, `trigger:CrankContraption` 45, `trigger:DamageDealtOnce` 39 |
| 639 | `(expr)` | `expr:DealDamage.NumDmg` 116, `expr:Token.TokenAmount` 104, `expr:GainLife.LifeAmount` 72 |
| 586 | `(trigger-param)` | `trigger-param:SpellCast.TargetsValid` 60, `trigger-param:Phase.CheckSVar` 52, `trigger-param:Drawn.Number` 49 |
| 440 | `(defined)` | `defined:PutCounter.You` 67, `defined:ChangeZone.TriggeredNewCardLKICopy` 33, `defined:Pump.TriggeredAttackerLKICopy` 29 |
| 387 | `(replacement)` | `replacement:Untap` 54, `replacement:DamageDone.Prevent` 46, `replacement:DamageDone.DmgTwice` 21 |
| 380 | `ChangeZone` | `param:ChangeZone.ActivationZone` 73, `param:ChangeZone.Duration` 59, `param:ChangeZone.DefinedPlayer` 25 |
| 364 | `(static-param)` | `static-param:Continuous.AddTrigger` 75, `static-param:Continuous.AddAbility.Mana` 44, `static-param:Continuous.AddAbility.Pump` 25 |
| 273 | `(trigger-valid)` | `trigger-valid:Card.AttachedBy` 20, `trigger-valid:Card.Self+IsSaddled` 17, `trigger-valid:Card.EquippedBy` 15 |
| 227 | `(pump-param)` | `pump-param:KW.HIDDEN CARDNAME can't block.` 69, `pump-param:KW.HIDDEN CARDNAME's power and toughness are switched` 23, `pump-param:KW.Shroud` 18 |
| 172 | `(unless)` | `unless:cost:X` 20, `unless:cost:Discard<1/Card>` 16, `unless:cost:Y` 16 |
| 143 | `(targets)` | `targets:many` 82, `targets:Fight.count` 34, `targets:none` 20 |
| 135 | `Pump` | `param:Pump.Duration` 26, `param:Pump.ActivationZone` 23, `param:Pump.KWChoice` 18 |
| 112 | `(mana-cost)` | `mana-cost:SubCounter<X/STORAGE>` 12, `mana-cost:tapXType<1/Creature>` 8, `mana-cost:SubCounter<1/CHARGE>` 7 |
| 104 | `Draw` | `param:Draw.ValidTgts` 34, `param:Draw.ConditionCheckSVar` 11, `param:Draw.ReduceCost` 9 |
| 101 | `(token-param)` | `token-param:AtEOT` 25, `token-param:ActivationZone` 21, `token-param:RememberTokens` 14 |
| 96 | `PutCounter` | `param:PutCounter.DividedAsYouChoose` 25, `param:PutCounter.PowerUp` 17, `param:PutCounter.ActivationZone` 11 |
| 94 | `Discard` | `param:Discard.Mode` 63, `param:Discard.UnlessType` 11, `param:Discard.AnyNumber` 6 |
| 89 | `(animate)` | `animate:colors` 43, `animate:remove-types` 34, `animate:half-pt` 8 |
| 78 | `DealDamage` | `param:DealDamage.ReplaceDyingDefined` 21, `param:DealDamage.DamageSource` 15, `param:DealDamage.ActivationZone` 7 |
| 78 | `Sacrifice` | `param:Sacrifice.SacValid-missing` 53, `param:Sacrifice.RememberSacrificed` 9, `param:Sacrifice.SacMessage` 8 |
| 60 | `GenericChoice` | `api:GenericChoice` 60 |
| 58 | `(zone)` | `zone:Continuous.AffectedZone.Graveyard` 10, `zone:ChangeZone.Origin.All` 8, `zone:Continuous.AffectedZone.All` 7 |
| 49 | `RollDice` | `api:RollDice` 49 |
| 48 | `FlipCoin` | `api:FlipCoin` 48 |
| 47 | `Amass` | `api:Amass` 47 |
| 47 | `MakeCard` | `api:MakeCard` 47 |
| 44 | `(trigger-zone)` | `trigger-zone:TriggerZones.Graveyard` 31, `trigger-zone:TriggerZones.Command` 9, `trigger-zone:Destination.Ante` 4 |
| 43 | `Protection` | `api:Protection` 43 |
| 41 | `SubAbility` | `param:SubAbility` 41 |
| 40 | `(repeat)` | `repeat:DealDamage.NumDmg.expr` 7, `repeat:LoseLife.LifeAmount.expr` 7, `repeat:Sacrifice.Amount.expr` 3 |
| 40 | `(token-owner)` | `token-owner:TriggeredCardController` 26, `token-owner:Player` 7, `token-owner:TriggeredPlayer` 2 |
| 38 | `TapOrUntap` | `api:TapOrUntap` 38 |
| 37 | `(count)` | `count:AffectedX` 6, `count:ValidExile` 5, `count:Devotion` 3 |
| 35 | `(attach)` | `attach:not-a-spell` 35 |
| 34 | `Branch` | `param:Branch.BranchConditionSVar` 28, `param:Branch.ValidTgts` 4, `param:Branch.ActivationLimit` 1 |
| 34 | `Dig` | `param:Dig.ValidTgts` 13, `param:Dig.Tapped` 7, `param:Dig.ActivationZone` 3 |
| 33 | `Debuff` | `api:Debuff` 33 |
| 31 | `(produced)` | `produced:Chosen` 15, `produced:Combo AnyDifferent` 3, `produced:Combo B Chosen` 2 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 3580 have a spec parser, 3427 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1251 | `Enchant` | `keyword:Enchant.selector` 18 |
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

