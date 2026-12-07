Generated 2026-12-07 from commander-rules 2b558b2bb (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 19421 (54.8%)
- Partly automated (something automated, something blocked): 3039 (8.6%)
- Manual (nothing automated, something blocked): 13011 (36.7%)
- Files: 34482, faces: 35471
- Faces with anything automated: 19854 (56.0%)
- Faces with no abilities, statics or replacements: 2412 (6.8%)
- Faces with abilities, all automated: 17009 (48.0%)
- Faces vetoed by a static or replacement: 2968 (8.4%)
- Abilities supported: 20495 / 36671 (55.9%)
- Spell abilities (SP$) supported: 4085 / 7774 (52.5%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 405 | `targets:none` |
| 320 | `static:count` |
| 245 | `param:ChangeZone.ChangeType` |
| 213 | `attach:not-a-spell` |
| 207 | `param:ChangeZone.DefinedPlayer` |
| 205 | `replacement:remembered` |
| 198 | `valid:Player` |
| 194 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 183 | `static-param:Continuous.SetPower` |
| 183 | `static-param:Continuous.SetToughness` |
| 180 | `expr:DealDamage.NumDmg` |
| 177 | `param:ChangeZone.Chooser` |
| 174 | `api:MakeCard` |
| 171 | `param:ChangeZone.Hidden` |
| 163 | `static-param:Continuous.EffectZone` |
| 158 | `trigger:ChaosEnsues` |
| 155 | `static-param:Continuous.AddKeyword` |
| 154 | `param:Play.nothing-remembered` |
| 151 | `static-param:Continuous.AddTrigger` |
| 145 | `static-param:Continuous.AddSVar` |
| 136 | `param:Draw.ConditionPresent` |
| 136 | `trigger-param:Phase.IsPresent` |
| 131 | `trigger:remembered` |
| 129 | `expr:Pump.NumAtt` |
| 128 | `param:ChangeZone.ConditionPresent` |

## Sole blockers

7429 faces have exactly one blocking reason (fixing it automates the face); 8621 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 36 | `targets:Fight.count` |
| 34 | `expr:DealDamage.NumDmg` |
| 25 | `param:DealDamage.ReplaceDyingDefined` |
| 24 | `expr:Draw.NumCards` |
| 22 | `api:AddTurn` |
| 22 | `expr:Token.TokenAmount` |
| 19 | `api:PermanentCreature` |
| 19 | `targets:many` |
| 18 | `api:Repeat` |
| 17 | `grants:Abilities` |
| 16 | `defined:LoseLife.Targeted` |
| 16 | `expr:GainLife.LifeAmount` |
| 15 | `api:Fog` |
| 15 | `param:DestroyAll.RememberDestroyed` |
| 14 | `static:mode.Continuous` |
| 13 | `api:Clash` |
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
| 10 | `valid:cmcLEX` |
| 9 | `api:MakeCard` |
| 9 | `defined:DealDamage.Targeted` |
| 9 | `expr:DamageAll.NumDmg` |
| 9 | `expr:Pump.NumAtt` |
| 9 | `expr:PutCounter.CounterNum` |
| 8 | `api:RearrangeTopOfLibrary` |
| 8 | `api:RevealHand` |
| 8 | `api:Seek` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 82 | `trigger:SetInMotion` |
| 47 | `expr:Token.TokenAmount` |
| 45 | `api:MakeCard` |
| 45 | `attach:not-a-spell` |
| 45 | `trigger:CrankContraption` |
| 43 | `defined:ChangeZone.TriggeredNewCardLKICopy` |
| 43 | `expr:DealDamage.NumDmg` |
| 40 | `trigger:Always` |
| 39 | `defined:Pump.TriggeredAttackerLKICopy` |
| 35 | `trigger:CounterAddedOnce` |
| 35 | `trigger:Specializes` |
| 34 | `trigger-param:Phase.CheckSVar` |
| 33 | `api:Connive` |
| 32 | `defined:Discard.TriggeredTarget` |
| 32 | `trigger:Mutates` |
| 31 | `api:AlterAttribute` |
| 31 | `api:Debuff` |
| 31 | `api:TapOrUntap` |
| 30 | `trigger:UnlockDoor` |
| 29 | `expr:PutCounter.CounterNum` |
| 29 | `trigger-param:Phase.WerewolfTransformCondition` |
| 29 | `trigger-param:Phase.WerewolfUntransformCondition` |
| 28 | `trigger:AbilityCast` |
| 27 | `api:Seek` |
| 27 | `param:SubAbility` |
| 27 | `trigger:Transformed` |
| 25 | `trigger-param:ChangesZoneAll.ActivationLimit` |
| 24 | `trigger-param:ChangesZone.OptionalDecider` |
| 23 | `api:Venture` |
| 23 | `expr:Draw.NumCards` |
| 23 | `expr:GainLife.LifeAmount` |
| 23 | `trigger:Exploited` |
| 22 | `trigger:AttackersDeclaredOneTarget` |
| 22 | `valid:ControlledBy TriggeredDefendingPlayer` |
| 22 | `valid:ControlledBy TriggeredTarget` |
| 21 | `token-param:ActivationZone` |
| 20 | `api:Goad` |
| 20 | `api:RearrangeTopOfLibrary` |
| 20 | `expr:Pump.NumAtt` |
| 20 | `trigger-valid:Card.Self+IsSaddled` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 31 | `static-param:Continuous.AddTrigger` |
| 27 | `static-param:Continuous.GainControl` |
| 26 | `static:ReduceCost:amount:X` |
| 22 | `replacement:Moved.ETBTapped` |
| 21 | `replacement:DamageDone.Prevent` |
| 21 | `static:CantBlockBy` |
| 20 | `static-param:Continuous.CanBlockAmount` |
| 16 | `static:CombatDamageToughness` |
| 15 | `static-param:Continuous.AddSVar` |
| 13 | `static-param:Continuous.AddStaticAbility` |
| 12 | `replacement:DamageDone.DBReplace` |
| 12 | `static-param:Continuous.Condition` |
| 12 | `static-param:Continuous.RemoveLandTypes` |
| 12 | `static:AssignCombatDamageAsUnblocked` |
| 12 | `static:CantAttack` |
| 12 | `static:CantAttack,CantBlock` |
| 11 | `static-param:Continuous.EffectZone` |
| 10 | `replacement:DamageDone.Counters` |
| 10 | `replacement:DamageDone.DBRemoveCounters` |
| 10 | `replacement:Moved.Exile` |
| 10 | `static-param:Continuous.AddAbility.DealDamage` |
| 10 | `static:IgnoreLandWalk` |
| 10 | `valid:You` |
| 10 | `zone:Continuous.AffectedZone.Graveyard` |
| 9 | `count:AffectedX` |
| 9 | `replacement:CreateToken.DBReplace` |
| 9 | `replacement:Untap` |
| 9 | `static-param:Continuous.AddHiddenKeyword` |
| 9 | `static-param:Continuous.SetColor` |
| 9 | `static:Panharmonicon` |
| 9 | `type:ChosenType` |
| 8 | `replacement:DamageDone.DmgTwice` |
| 8 | `replacement:Moved.DBExile` |
| 8 | `static-param:Continuous.AddType` |
| 8 | `zone:Continuous.AffectedZone.All` |
| 7 | `replacement:CreateToken.TokenReplace` |
| 7 | `replacement:DamageDone.DmgPlus1` |
| 7 | `replacement:Moved.PayBeforeETB` |
| 7 | `static-param:Continuous.AddAbility.Mana` |
| 7 | `static-param:Continuous.RemoveKeyword` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 691 | `(trigger)` | `trigger:SetInMotion` 82, `trigger:CrankContraption` 45, `trigger:Always` 40 |
| 592 | `(valid)` | `valid:ControlledBy TriggeredDefendingPlayer` 22, `valid:ControlledBy TriggeredTarget` 22, `valid:cmcLEX` 20 |
| 522 | `(defined)` | `defined:ChangeZone.TriggeredNewCardLKICopy` 43, `defined:Pump.TriggeredAttackerLKICopy` 40, `defined:Discard.TriggeredTarget` 33 |
| 494 | `(expr)` | `expr:DealDamage.NumDmg` 77, `expr:Token.TokenAmount` 69, `expr:Draw.NumCards` 47 |
| 460 | `(static)` | `static:ReduceCost:amount:X` 26, `static:CantBlockBy` 21, `static:mode.Continuous` 19 |
| 422 | `(trigger-param)` | `trigger-param:Phase.CheckSVar` 34, `trigger-param:Phase.WerewolfTransformCondition` 29, `trigger-param:Phase.WerewolfUntransformCondition` 29 |
| 309 | `(replacement)` | `replacement:Moved.ETBTapped` 22, `replacement:DamageDone.Prevent` 21, `replacement:DamageDone.DBReplace` 12 |
| 304 | `ChangeZone` | `param:ChangeZone.DefinedPlayer` 27, `param:ChangeZone.WithCountersType` 25, `param:ChangeZone.Shuffle` 19 |
| 281 | `(static-param)` | `static-param:Continuous.AddTrigger` 31, `static-param:Continuous.GainControl` 27, `static-param:Continuous.CanBlockAmount` 20 |
| 223 | `(trigger-valid)` | `trigger-valid:Card.Self+IsSaddled` 20, `trigger-valid:Creature.DamagedBy` 14, `trigger-valid:Card.Self+wasCastByYou` 13 |
| 168 | `(unless)` | `unless:cost:Discard<1/Card>` 20, `unless:payer:Player` 6, `unless:cost:PayLife<2>` 5 |
| 161 | `(pump-param)` | `pump-param:KW.Shroud` 22, `pump-param:KW.Fear` 18, `pump-param:KW.HIDDEN All creatures able to block CARDNAME do so.` 11 |
| 124 | `(mana-cost)` | `mana-cost:SubCounter<X/STORAGE>` 12, `mana-cost:tapXType<1/Creature>` 8, `mana-cost:SubCounter<1/CHARGE>` 7 |
| 113 | `Pump` | `param:Pump.Duration` 21, `param:Pump.KWChoice` 20, `param:Pump.AtEOT` 18 |
| 107 | `(targets)` | `targets:Fight.count` 44, `targets:many` 28, `targets:none` 27 |
| 93 | `PutCounter` | `param:PutCounter.DividedAsYouChoose` 28, `param:PutCounter.PowerUp` 19, `param:PutCounter.Exhaust` 11 |
| 76 | `(token-param)` | `token-param:ActivationZone` 21, `token-param:AttachedTo` 8, `token-param:AtEOT` 6 |
| 76 | `DealDamage` | `param:DealDamage.ReplaceDyingDefined` 26, `param:DealDamage.DamageSource` 12, `param:DealDamage.ConditionCheckSVar` 4 |
| 56 | `(zone)` | `zone:Continuous.AffectedZone.Graveyard` 10, `zone:Continuous.AffectedZone.All` 8, `zone:Continuous.AffectedZone.Stack` 6 |
| 54 | `MakeCard` | `api:MakeCard` 54 |
| 52 | `Draw` | `param:Draw.CheckSVar` 8, `param:Draw.ConditionCheckSVar` 8, `param:Draw.Activation` 6 |
| 47 | `Dig` | `param:Dig.ValidTgts` 18, `param:Dig.Tapped` 10, `param:Dig.Choser` 2 |
| 45 | `(attach)` | `attach:not-a-spell` 45 |
| 44 | `(grants)` | `grants:Abilities` 28, `grants:staticAbilities` 11, `grants:Replacements` 4 |
| 44 | `Discard` | `param:Discard.UnlessType` 12, `param:Discard.RevealNumber` 9, `param:Discard.AnyNumber` 7 |
| 43 | `(count)` | `count:AffectedX` 9, `count:ValidExile` 5, `count:Devotion` 4 |
| 43 | `(repeat)` | `repeat:DealDamage.NumDmg.expr` 7, `repeat:LoseLife.LifeAmount.expr` 7, `repeat:Sacrifice.Amount.expr` 3 |
| 39 | `TapOrUntap` | `api:TapOrUntap` 39 |
| 37 | `(prompt)` | `prompt:after-changezone` 10, `prompt:after-discard` 5, `prompt:after-rolldice` 5 |
| 37 | `Debuff` | `api:Debuff` 37 |
| 36 | `AlterAttribute` | `api:AlterAttribute` 36 |
| 35 | `Connive` | `api:Connive` 35 |
| 35 | `Seek` | `api:Seek` 35 |
| 34 | `AddTurn` | `api:AddTurn` 34 |
| 31 | `(duration)` | `duration:GainControl` 14, `duration:UntilYourNextEndStep` 4, `duration:AsLongAsControl` 3 |
| 31 | `Branch` | `param:Branch.BranchConditionSVar` 25, `param:Branch.ValidTgts` 4, `param:Branch.ActivationLimit` 1 |
| 30 | `(produced)` | `produced:Chosen` 15, `produced:Combo AnyDifferent` 3, `produced:Combo B Chosen` 2 |
| 29 | `Repeat` | `api:Repeat` 29 |
| 28 | `RearrangeTopOfLibrary` | `api:RearrangeTopOfLibrary` 28 |
| 27 | `SubAbility` | `param:SubAbility` 27 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 4909 have a spec parser, 4628 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1263 | `Enchant` | `keyword:Enchant.selector` 6 |
| 656 | 625 | `Equip` | `keyword:Equip.selector` 14, `keyword:Equip.cost` 10, `keyword:Equip.reducecost` 7 |
| 479 | 427 | `etbCounter` | `keyword:etbCounter.count` 39, `keyword:etbCounter.condition` 12, `keyword:etbCounter.type` 1 |
| 430 | 166 | `ETBReplacement` | `keyword:ETBReplacement.etbcopy:param:AddSVars` 11, `keyword:ETBReplacement.etbcopy:param:Clone.AddSVars` 11, `keyword:ETBReplacement.etbcopy:param:ChoiceZone` 10, `keyword:ETBReplacement.etbcopy:param:Clone.ChoiceZone` 10 |
| 306 | 306 | `Cycling` |  |
| 241 | 239 | `Kicker` | `keyword:Kicker.cost:unknown:Forage` 1, `keyword:Kicker.cost:unknown:XMin1` 1 |
| 222 | 215 | `Protection` | `keyword:Protection.selector` 7 |
| 218 | 212 | `Flashback` | `keyword:Flashback.field:extra` 6, `keyword:Flashback.cost:unknown:XMin1` 1 |
| 193 | 193 | `Crew` |  |
| 132 | 132 | `Devoid` |  |
| 107 | 107 | `Prowess` |  |
| 106 | 106 | `Convoke` |  |
| 106 | 106 | `TypeCycling` |  |
| 80 | 80 | `Cumulative upkeep` |  |
| 79 | 79 | `Affinity` |  |
| 76 | 30 | `Class` | `keyword:Class.level-trigger` 26, `keyword:Class.gated` 10, `keyword:Class.replacement` 6, `keyword:Class.svar-missing` 4 |
| 69 | 0 | `Station` | `keyword:Station-threshold` 69 |
| 58 | 58 | `Unearth` |  |
| 55 | 55 | `Foretell` |  |
| 42 | 42 | `Cascade` |  |
| 40 | 40 | `Buyback` |  |
| 37 | 37 | `Storm` |  |
| 36 | 36 | `Evoke` |  |
| 33 | 32 | `Escape` | `keyword:Escape.escape:exileAmount` 1 |
| 24 | 23 | `Devour` | `keyword:Devour.count` 1 |
| 19 | 19 | `Multikicker` |  |

13514 further `K:` lines (220 keyword names) have no spec parser yet.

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
| 153 | `Morph` |
| 133 | `Double Strike` |
| 133 | `Landwalk` |
| 114 | `Indestructible` |
| 110 | `Hexproof` |
| 79 | `Partner` |
| 72 | `Suspend` |
| 63 | `Changeling` |
| 62 | `Madness` |
| 52 | `Echo` |
| 52 | `Partner with` |
| 48 | `StickerSheet` |

