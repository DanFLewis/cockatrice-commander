Generated 2026-12-05 from commander-rules 839ee9f21 (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 14207 (40.1%)
- Partly automated (something automated, something blocked): 3135 (8.8%)
- Manual (nothing automated, something blocked): 18129 (51.1%)
- Files: 34482, faces: 35471
- Faces with anything automated: 14733 (41.5%)
- Faces with no abilities, statics or replacements: 2475 (7.0%)
- Faces with abilities, all automated: 11732 (33.1%)
- Faces vetoed by a static or replacement: 4361 (12.3%)
- Abilities supported: 14416 / 36319 (39.7%)
- Spell abilities (SP$) supported: 3011 / 7774 (38.7%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 1035 | `targets:none` |
| 525 | `static:mode.Continuous` |
| 364 | `expr:DealDamage.NumDmg` |
| 314 | `static:count` |
| 309 | `prompt:after-draw` |
| 279 | `api:RepeatEach` |
| 279 | `trigger-param:Phase.IsPresent` |
| 277 | `param:Pump.Duration` |
| 275 | `api:ChooseCard` |
| 268 | `valid:Player` |
| 253 | `param:Discard.Mode` |
| 251 | `static-param:Continuous.AddTrigger` |
| 242 | `param:ChangeZone.ChangeType` |
| 238 | `targets:many` |
| 236 | `static-param:Continuous.EffectZone` |
| 210 | `attach:not-a-spell` |
| 207 | `param:ChangeZone.DefinedPlayer` |
| 204 | `expr:Draw.NumCards` |
| 201 | `replacement:remembered` |
| 199 | `param:ChangeZone.GainControl` |
| 198 | `expr:Token.TokenAmount` |
| 196 | `param:Untap.Defined` |
| 183 | `static-param:Continuous.SetPower` |
| 183 | `static-param:Continuous.SetToughness` |
| 180 | `static-param:Continuous.AddSVar` |

## Sole blockers

9573 faces have exactly one blocking reason (fixing it automates the face); 11691 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 65 | `param:Counter.UnlessCost` |
| 61 | `api:RepeatEach` |
| 58 | `targets:many` |
| 47 | `expr:DealDamage.NumDmg` |
| 43 | `param:Discard.Mode` |
| 36 | `prompt:after-draw` |
| 29 | `valid:nonBlack` |
| 25 | `static:mode.Continuous` |
| 23 | `expr:Token.TokenAmount` |
| 21 | `defined:PutCounter.Targeted` |
| 21 | `expr:Draw.NumCards` |
| 20 | `param:DealDamage.ReplaceDyingDefined` |
| 18 | `api:Branch` |
| 18 | `api:Repeat` |
| 18 | `expr:GainLife.LifeAmount` |
| 18 | `param:Draw.ValidTgts` |
| 17 | `api:Amass` |
| 17 | `grants:Triggers` |
| 16 | `api:PermanentCreature` |
| 16 | `api:RollDice` |
| 16 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 15 | `api:CopySpellAbility` |
| 15 | `valid:cmcLEX` |
| 14 | `api:GenericChoice` |
| 13 | `api:Fog` |
| 13 | `api:Protection` |
| 13 | `expr:Dig.DigNum` |
| 12 | `api:AddTurn` |
| 12 | `targets:none` |
| 11 | `api:ChangeTargets` |
| 11 | `api:EachDamage` |
| 11 | `api:ExchangeControl` |
| 11 | `api:RingTemptsYou` |
| 11 | `grants:Abilities` |
| 11 | `valid:Player` |
| 11 | `valid:cmcEQX` |
| 10 | `api:Clash` |
| 10 | `api:Learn` |
| 10 | `api:Vote` |
| 10 | `expr:DamageAll.NumDmg` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 107 | `trigger:TurnFaceUp` |
| 98 | `prompt:after-draw` |
| 82 | `trigger:SetInMotion` |
| 77 | `trigger:Sacrificed` |
| 74 | `expr:Token.TokenAmount` |
| 71 | `valid:StrictlyOther` |
| 70 | `trigger:Blocks` |
| 64 | `expr:DealDamage.NumDmg` |
| 64 | `param:ChangeZone.ActivationZone` |
| 59 | `param:ChangeZone.Duration` |
| 59 | `trigger-param:SpellCast.TargetsValid` |
| 57 | `defined:PutCounter.You` |
| 54 | `api:CopySpellAbility` |
| 53 | `param:Sacrifice.SacValid-missing` |
| 51 | `expr:GainLife.LifeAmount` |
| 51 | `trigger-param:Phase.CheckSVar` |
| 50 | `param:Pump.ActivationLimit` |
| 47 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 45 | `trigger-param:Drawn.Number` |
| 45 | `trigger:CrankContraption` |
| 44 | `api:Branch` |
| 44 | `trigger:TapsForMana` |
| 43 | `trigger-valid:Card.Self+kicked` |
| 41 | `api:RepeatEach` |
| 41 | `valid:Player` |
| 40 | `trigger-param:ChangesZone.CheckSVar` |
| 39 | `param:SubAbility` |
| 38 | `static:mode.Continuous` |
| 37 | `api:GenericChoice` |
| 37 | `api:MakeCard` |
| 37 | `expr:Draw.NumCards` |
| 37 | `param:PutCounter.SorcerySpeed` |
| 37 | `trigger:DamageDealtOnce` |
| 36 | `api:FlipCoin` |
| 35 | `targets:none` |
| 35 | `trigger-param:Phase.IsPresent` |
| 33 | `animate:colors` |
| 32 | `attach:not-a-spell` |
| 32 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 32 | `param:Pump.SorcerySpeed` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 94 | `static:AlternativeCost` |
| 73 | `static-param:Continuous.AddTrigger` |
| 72 | `static:CantBlockBy` |
| 54 | `static:CantAttack` |
| 45 | `replacement:DamageDone.Prevent` |
| 41 | `static-param:Continuous.AddAbility.Mana` |
| 41 | `static:CantAttack,CantBlock` |
| 36 | `static:CantBeCast` |
| 36 | `static:CastWithFlash` |
| 36 | `static:ReduceCost:amount:X` |
| 36 | `static:ReduceCost:cond:ValidTarget` |
| 32 | `replacement:Untap` |
| 25 | `static-param:Continuous.AddAbility.Pump` |
| 25 | `static:Panharmonicon` |
| 25 | `static:ReduceCost:cond:IsPresent` |
| 22 | `static:OptionalAttackCost` |
| 21 | `replacement:DamageDone.DmgTwice` |
| 21 | `static-param:Continuous.AddAbility.DealDamage` |
| 19 | `replacement:Moved.DBTap` |
| 19 | `static-param:Continuous.CanBlockAmount` |
| 18 | `replacement:DamageDone.DBReplace` |
| 18 | `static-param:Continuous.GainControl` |
| 18 | `static:CanAttackDefender` |
| 18 | `static:CantTarget` |
| 17 | `replacement:Moved.ETBTapped` |
| 16 | `static:CantBeActivated` |
| 15 | `static:ReduceCost:cond:CheckSVar` |
| 15 | `valid:equipped` |
| 14 | `static:CantBlock` |
| 13 | `replacement:AddCounter.AddOneMoreCounters` |
| 13 | `static:CantAttack,CantBlock,CantBeActivated` |
| 13 | `static:CombatDamageToughness` |
| 12 | `static-param:Continuous.AddStaticAbility` |
| 12 | `static:AssignCombatDamageAsUnblocked` |
| 12 | `static:CantAttackUnless` |
| 11 | `static-param:Continuous.EffectZone` |
| 10 | `static:IgnoreLandWalk` |
| 10 | `valid:Attached` |
| 10 | `zone:Continuous.AffectedZone.Graveyard` |
| 9 | `replacement:CreateToken.DBReplace` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 969 | `(trigger)` | `trigger:TurnFaceUp` 107, `trigger:SetInMotion` 82, `trigger:Sacrificed` 77 |
| 912 | `(valid)` | `valid:StrictlyOther` 72, `valid:Player` 53, `valid:nonBlack` 48 |
| 897 | `(static)` | `static:AlternativeCost` 94, `static:CantBlockBy` 72, `static:mode.Continuous` 63 |
| 577 | `(expr)` | `expr:DealDamage.NumDmg` 111, `expr:Token.TokenAmount` 97, `expr:GainLife.LifeAmount` 69 |
| 543 | `(trigger-param)` | `trigger-param:SpellCast.TargetsValid` 59, `trigger-param:Phase.CheckSVar` 51, `trigger-param:Drawn.Number` 45 |
| 496 | `(defined)` | `defined:PutCounter.You` 62, `defined:PutCounter.Targeted` 47, `defined:ChangeZone.TriggeredNewCardLKICopy` 32 |
| 380 | `(replacement)` | `replacement:DamageDone.Prevent` 45, `replacement:Untap` 32, `replacement:DamageDone.DmgTwice` 21 |
| 351 | `(static-param)` | `static-param:Continuous.AddTrigger` 73, `static-param:Continuous.AddAbility.Mana` 41, `static-param:Continuous.AddAbility.Pump` 25 |
| 348 | `ChangeZone` | `param:ChangeZone.ActivationZone` 64, `param:ChangeZone.Duration` 59, `param:ChangeZone.DefinedPlayer` 24 |
| 288 | `(trigger-valid)` | `trigger-valid:Card.Self+kicked` 43, `trigger-valid:Card.AttachedBy` 20, `trigger-valid:Card.Self+IsSaddled` 16 |
| 216 | `(pump-param)` | `pump-param:KW.HIDDEN CARDNAME can't block.` 63, `pump-param:KW.HIDDEN CARDNAME's power and toughness are switched` 23, `pump-param:KW.Fear` 17 |
| 205 | `Pump` | `param:Pump.ActivationLimit` 50, `param:Pump.SorcerySpeed` 32, `param:Pump.ActivationZone` 22 |
| 146 | `(prompt)` | `prompt:after-draw` 134, `prompt:after-changezone` 5, `prompt:after-sacrifice` 4 |
| 129 | `(unless)` | `unless:cost:Discard<1/Card>` 14, `unless:payer:TriggeredActivator` 8, `unless:payer:TargetedController` 6 |
| 124 | `(targets)` | `targets:many` 71, `targets:none` 47, `targets:Counter.TargetType.Activated` 6 |
| 108 | `(mana-cost)` | `mana-cost:SubCounter<X/STORAGE>` 12, `mana-cost:SubCounter<1/CHARGE>` 7, `mana-cost:tapXType<1/Creature>` 7 |
| 104 | `(token-param)` | `token-param:SorcerySpeed` 20, `token-param:TokenAttacking` 17, `token-param:AtEOT` 16 |
| 103 | `PutCounter` | `param:PutCounter.SorcerySpeed` 37, `param:PutCounter.DividedAsYouChoose` 22, `param:PutCounter.PowerUp` 15 |
| 102 | `Counter` | `param:Counter.UnlessCost` 86, `param:Counter.TargetValidTargeting` 14, `param:Counter.ConditionCheckSVar` 1 |
| 102 | `RepeatEach` | `api:RepeatEach` 102 |
| 91 | `Discard` | `param:Discard.Mode` 68, `param:Discard.SorcerySpeed` 12, `param:Discard.RememberDiscarded` 5 |
| 89 | `Draw` | `param:Draw.ValidTgts` 30, `param:Draw.ReduceCost` 8, `param:Draw.CheckSVar` 7 |
| 76 | `DealDamage` | `param:DealDamage.ReplaceDyingDefined` 21, `param:DealDamage.DamageSource` 14, `param:DealDamage.ActivationZone` 7 |
| 74 | `Sacrifice` | `param:Sacrifice.SacValid-missing` 53, `param:Sacrifice.SacMessage` 8, `param:Sacrifice.RememberSacrificed` 6 |
| 71 | `(animate)` | `animate:colors` 33, `animate:remove-types` 27, `animate:half-pt` 8 |
| 69 | `CopySpellAbility` | `api:CopySpellAbility` 69 |
| 62 | `Branch` | `api:Branch` 62 |
| 55 | `(zone)` | `zone:Continuous.AffectedZone.Graveyard` 10, `zone:ChangeZone.Origin.All` 8, `zone:Continuous.AffectedZone.All` 7 |
| 51 | `GenericChoice` | `api:GenericChoice` 51 |
| 47 | `RollDice` | `api:RollDice` 47 |
| 46 | `Amass` | `api:Amass` 46 |
| 46 | `MakeCard` | `api:MakeCard` 46 |
| 44 | `(trigger-zone)` | `trigger-zone:TriggerZones.Graveyard` 31, `trigger-zone:TriggerZones.Command` 9, `trigger-zone:Destination.Ante` 4 |
| 44 | `FlipCoin` | `api:FlipCoin` 44 |
| 41 | `(grants)` | `grants:Triggers` 23, `grants:Abilities` 12, `grants:staticAbilities` 5 |
| 40 | `Protection` | `api:Protection` 40 |
| 39 | `(token-owner)` | `token-owner:TriggeredCardController` 26, `token-owner:Player` 7, `token-owner:Opponent` 1 |
| 39 | `SubAbility` | `param:SubAbility` 39 |
| 36 | `(count)` | `count:AffectedX` 6, `count:ValidExile` 5, `count:Devotion` 3 |
| 33 | `TapOrUntap` | `api:TapOrUntap` 33 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 3580 have a spec parser, 3258 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1251 | `Enchant` | `keyword:Enchant.selector` 18 |
| 656 | 625 | `Equip` | `keyword:Equip.selector` 14, `keyword:Equip.cost` 10, `keyword:Equip.reducecost` 7 |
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

