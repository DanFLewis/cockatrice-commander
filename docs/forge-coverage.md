Generated 2026-12-06 from commander-rules 4599cbc53 (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 18060 (50.9%)
- Partly automated (something automated, something blocked): 3158 (8.9%)
- Manual (nothing automated, something blocked): 14253 (40.2%)
- Files: 34482, faces: 35471
- Faces with anything automated: 18558 (52.3%)
- Faces with no abilities, statics or replacements: 2475 (7.0%)
- Faces with abilities, all automated: 15585 (43.9%)
- Faces vetoed by a static or replacement: 3263 (9.2%)
- Abilities supported: 18821 / 36319 (51.8%)
- Spell abilities (SP$) supported: 3872 / 7774 (49.8%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 394 | `targets:none` |
| 313 | `static:count` |
| 261 | `valid:Player` |
| 242 | `param:ChangeZone.ChangeType` |
| 212 | `attach:not-a-spell` |
| 207 | `param:ChangeZone.DefinedPlayer` |
| 203 | `replacement:remembered` |
| 194 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 186 | `expr:DealDamage.NumDmg` |
| 183 | `static-param:Continuous.SetPower` |
| 183 | `static-param:Continuous.SetToughness` |
| 176 | `param:ChangeZone.Chooser` |
| 173 | `api:MakeCard` |
| 172 | `defined:PutCounter.You` |
| 168 | `animate:remove-types` |
| 168 | `param:ChangeZone.Hidden` |
| 164 | `animate:colors` |
| 161 | `static-param:Continuous.EffectZone` |
| 158 | `trigger:ChaosEnsues` |
| 152 | `static-param:Continuous.AddTrigger` |
| 151 | `param:Play.nothing-remembered` |
| 149 | `static-param:Continuous.AddKeyword` |
| 145 | `static-param:Continuous.AddSVar` |
| 144 | `expr:Token.TokenAmount` |
| 143 | `expr:Draw.NumCards` |

## Sole blockers

8264 faces have exactly one blocking reason (fixing it automates the face); 9147 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 35 | `expr:DealDamage.NumDmg` |
| 35 | `targets:Fight.count` |
| 25 | `param:Draw.ValidTgts` |
| 25 | `pump-param:KW.HIDDEN This card doesn't untap during your next untap step.` |
| 24 | `param:DealDamage.ReplaceDyingDefined` |
| 22 | `expr:Token.TokenAmount` |
| 21 | `expr:Draw.NumCards` |
| 20 | `api:AddTurn` |
| 20 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 19 | `api:PermanentCreature` |
| 18 | `api:Repeat` |
| 18 | `api:RollDice` |
| 17 | `api:GenericChoice` |
| 16 | `expr:GainLife.LifeAmount` |
| 15 | `grants:Abilities` |
| 14 | `param:DestroyAll.RememberDestroyed` |
| 14 | `static:mode.Continuous` |
| 14 | `valid:cmcLEX` |
| 13 | `api:Fog` |
| 13 | `api:Learn` |
| 13 | `unless:cost:X` |
| 12 | `api:EachDamage` |
| 12 | `api:RingTemptsYou` |
| 12 | `api:Vote` |
| 12 | `param:ChangeZone.WithCountersType` |
| 12 | `param:PutCounter.DividedAsYouChoose` |
| 12 | `unless:cost:Y` |
| 11 | `api:Clash` |
| 11 | `api:ExchangeControl` |
| 11 | `api:TwoPiles` |
| 11 | `expr:Sacrifice.Amount` |
| 11 | `targets:many` |
| 11 | `targets:none` |
| 11 | `unless:cost:Discard<1/Card>` |
| 11 | `valid:Player` |
| 10 | `api:Empower` |
| 10 | `param:Branch.BranchConditionSVar` |
| 10 | `param:ChangeZone.DefinedPlayer` |
| 10 | `token-param:AtEOT` |
| 9 | `api:MakeCard` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 82 | `trigger:SetInMotion` |
| 69 | `defined:PutCounter.You` |
| 63 | `param:ChangeZone.Duration` |
| 62 | `trigger-param:SpellCast.TargetsValid` |
| 57 | `expr:Token.TokenAmount` |
| 54 | `trigger-param:Drawn.Number` |
| 53 | `pump-param:KW.HIDDEN CARDNAME can't block.` |
| 50 | `trigger-param:Phase.CheckSVar` |
| 45 | `api:GenericChoice` |
| 45 | `expr:DealDamage.NumDmg` |
| 45 | `trigger:CrankContraption` |
| 43 | `animate:colors` |
| 42 | `animate:remove-types` |
| 42 | `api:MakeCard` |
| 42 | `valid:Player` |
| 40 | `api:FlipCoin` |
| 38 | `attach:not-a-spell` |
| 38 | `trigger:Always` |
| 35 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 35 | `trigger:Specializes` |
| 34 | `trigger-param:Attacks.NoResolvingCheck` |
| 33 | `trigger:CounterAddedOnce` |
| 32 | `api:RollDice` |
| 32 | `trigger-valid:Card.AttachedBy` |
| 32 | `trigger:Mutates` |
| 31 | `expr:Draw.NumCards` |
| 31 | `expr:PutCounter.CounterNum` |
| 31 | `trigger-zone:TriggerZones.Graveyard` |
| 30 | `api:Connive` |
| 30 | `api:TapOrUntap` |
| 30 | `defined:Discard.TriggeredTarget` |
| 30 | `defined:Pump.TriggeredAttackerLKICopy` |
| 30 | `trigger:UnlockDoor` |
| 29 | `api:AlterAttribute` |
| 29 | `api:Debuff` |
| 29 | `trigger-param:Phase.WerewolfTransformCondition` |
| 29 | `trigger-param:Phase.WerewolfUntransformCondition` |
| 28 | `pump-param:KW.HIDDEN This card doesn't untap during your next untap step.` |
| 27 | `param:SubAbility` |
| 27 | `trigger:AbilityCast` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 48 | `static-param:Continuous.AffectedDefined` |
| 35 | `static:CantBlockBy` |
| 32 | `static-param:Continuous.AddTrigger` |
| 27 | `static:CastWithFlash:flash:spell-timing` |
| 26 | `static-param:Continuous.AddAbility.Pump` |
| 26 | `static-param:Continuous.GainControl` |
| 25 | `static:ReduceCost:amount:X` |
| 23 | `replacement:DamageDone.DmgTwice` |
| 23 | `static:OptionalAttackCost` |
| 22 | `replacement:Moved.ETBTapped` |
| 22 | `static-param:Continuous.AddAbility.DealDamage` |
| 21 | `replacement:DamageDone.Prevent` |
| 21 | `static:Panharmonicon` |
| 19 | `static-param:Continuous.CanBlockAmount` |
| 18 | `replacement:DamageDone.DBReplace` |
| 16 | `valid:equipped` |
| 15 | `static:CombatDamageToughness` |
| 14 | `static:CantAttack,CantBlock` |
| 12 | `static-param:Continuous.AddStaticAbility` |
| 12 | `static-param:Continuous.EffectZone` |
| 12 | `static:AssignCombatDamageAsUnblocked` |
| 12 | `static:CantAttack` |
| 11 | `static-param:Continuous.RemoveLandTypes` |
| 10 | `replacement:DamageDone.Counters` |
| 10 | `replacement:DamageDone.DBRemoveCounters` |
| 10 | `replacement:Moved.Exile` |
| 10 | `static:IgnoreLandWalk` |
| 10 | `valid:Attached` |
| 10 | `valid:You` |
| 10 | `zone:Continuous.AffectedZone.Graveyard` |
| 9 | `count:AffectedX` |
| 9 | `replacement:CreateToken.DBReplace` |
| 9 | `replacement:Untap` |
| 9 | `static-param:Continuous.SetColor` |
| 8 | `replacement:Moved.DBExile` |
| 8 | `static-param:Continuous.AddHiddenKeyword` |
| 8 | `static-param:Continuous.Condition` |
| 8 | `type:ChosenType` |
| 8 | `zone:Continuous.AffectedZone.All` |
| 7 | `replacement:CreateToken.TokenReplace` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 682 | `(valid)` | `valid:Player` 54, `valid:cmcLEX` 31, `valid:wasDealtDamageThisTurn` 25 |
| 660 | `(trigger)` | `trigger:SetInMotion` 82, `trigger:CrankContraption` 45, `trigger:Always` 38 |
| 588 | `(trigger-param)` | `trigger-param:SpellCast.TargetsValid` 62, `trigger-param:Drawn.Number` 54, `trigger-param:Phase.CheckSVar` 50 |
| 523 | `(expr)` | `expr:DealDamage.NumDmg` 80, `expr:Token.TokenAmount` 79, `expr:Draw.NumCards` 52 |
| 517 | `(static)` | `static:CantBlockBy` 35, `static:CastWithFlash:flash:spell-timing` 27, `static:ReduceCost:amount:X` 25 |
| 507 | `(defined)` | `defined:PutCounter.You` 74, `defined:ChangeZone.TriggeredNewCardLKICopy` 35, `defined:Discard.TriggeredTarget` 31 |
| 371 | `(static-param)` | `static-param:Continuous.AffectedDefined` 48, `static-param:Continuous.AddTrigger` 32, `static-param:Continuous.AddAbility.Pump` 26 |
| 346 | `ChangeZone` | `param:ChangeZone.Duration` 63, `param:ChangeZone.DefinedPlayer` 26, `param:ChangeZone.WithCountersType` 25 |
| 329 | `(replacement)` | `replacement:DamageDone.DmgTwice` 23, `replacement:Moved.ETBTapped` 22, `replacement:DamageDone.Prevent` 21 |
| 321 | `(trigger-valid)` | `trigger-valid:Card.AttachedBy` 32, `trigger-valid:Card.Self+IsSaddled` 20, `trigger-valid:Card.EquippedBy` 18 |
| 301 | `(pump-param)` | `pump-param:KW.HIDDEN CARDNAME can't block.` 73, `pump-param:KW.HIDDEN This card doesn't untap during your next untap step.` 53, `pump-param:KW.HIDDEN CARDNAME's power and toughness are switched` 23 |
| 179 | `(unless)` | `unless:cost:X` 20, `unless:cost:Discard<1/Card>` 18, `unless:cost:Y` 16 |
| 115 | `(mana-cost)` | `mana-cost:SubCounter<X/STORAGE>` 12, `mana-cost:tapXType<1/Creature>` 8, `mana-cost:SubCounter<1/CHARGE>` 7 |
| 110 | `(animate)` | `animate:colors` 48, `animate:remove-types` 48, `animate:half-pt` 9 |
| 108 | `Pump` | `param:Pump.Duration` 19, `param:Pump.KWChoice` 19, `param:Pump.AtEOT` 17 |
| 103 | `(token-param)` | `token-param:AtEOT` 25, `token-param:ActivationZone` 21, `token-param:RememberTokens` 17 |
| 96 | `Draw` | `param:Draw.ValidTgts` 40, `param:Draw.ConditionCheckSVar` 11, `param:Draw.CheckSVar` 8 |
| 91 | `(targets)` | `targets:Fight.count` 43, `targets:none` 25, `targets:many` 16 |
| 90 | `PutCounter` | `param:PutCounter.DividedAsYouChoose` 27, `param:PutCounter.PowerUp` 19, `param:PutCounter.Exhaust` 10 |
| 75 | `DealDamage` | `param:DealDamage.ReplaceDyingDefined` 25, `param:DealDamage.DamageSource` 11, `param:DealDamage.ConditionCheckSVar` 5 |
| 62 | `GenericChoice` | `api:GenericChoice` 62 |
| 54 | `(zone)` | `zone:Continuous.AffectedZone.Graveyard` 10, `zone:Continuous.AffectedZone.All` 8, `zone:ChangeZone.Origin.Stack` 5 |
| 51 | `MakeCard` | `api:MakeCard` 51 |
| 50 | `RollDice` | `api:RollDice` 50 |
| 48 | `FlipCoin` | `api:FlipCoin` 48 |
| 46 | `Dig` | `param:Dig.ValidTgts` 17, `param:Dig.Tapped` 10, `param:Dig.Choser` 2 |
| 44 | `(trigger-zone)` | `trigger-zone:TriggerZones.Graveyard` 31, `trigger-zone:TriggerZones.Command` 9, `trigger-zone:Destination.Ante` 4 |
| 42 | `Discard` | `param:Discard.UnlessType` 11, `param:Discard.RevealNumber` 9, `param:Discard.AnyNumber` 6 |
| 41 | `(repeat)` | `repeat:DealDamage.NumDmg.expr` 7, `repeat:LoseLife.LifeAmount.expr` 7, `repeat:Sacrifice.Amount.expr` 3 |
| 40 | `(count)` | `count:AffectedX` 9, `count:ValidExile` 5, `count:Devotion` 4 |
| 38 | `(attach)` | `attach:not-a-spell` 38 |
| 38 | `TapOrUntap` | `api:TapOrUntap` 38 |
| 35 | `Debuff` | `api:Debuff` 35 |
| 34 | `AlterAttribute` | `api:AlterAttribute` 34 |
| 33 | `Seek` | `api:Seek` 33 |
| 32 | `(grants)` | `grants:Abilities` 21, `grants:staticAbilities` 6, `grants:Replacements` 4 |
| 31 | `Branch` | `param:Branch.BranchConditionSVar` 25, `param:Branch.ValidTgts` 4, `param:Branch.ActivationLimit` 1 |
| 31 | `Connive` | `api:Connive` 31 |
| 30 | `(produced)` | `produced:Chosen` 15, `produced:Combo AnyDifferent` 3, `produced:Combo B Chosen` 2 |
| 30 | `AddTurn` | `api:AddTurn` 30 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 3604 have a spec parser, 3465 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1263 | `Enchant` | `keyword:Enchant.selector` 6 |
| 656 | 625 | `Equip` | `keyword:Equip.selector` 14, `keyword:Equip.cost` 10, `keyword:Equip.reducecost` 7 |
| 479 | 398 | `etbCounter` | `keyword:etbCounter.condition` 41, `keyword:etbCounter.count` 39, `keyword:etbCounter.type` 1 |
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
| 3351 | `Flying` |
| 1056 | `Trample` |
| 770 | `Vigilance` |
| 696 | `Haste` |
| 645 | `Flash` |
| 451 | `Reach` |
| 431 | `Menace` |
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
| 79 | `Partner` |

