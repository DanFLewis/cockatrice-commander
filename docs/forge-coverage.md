Generated 2026-12-07 from commander-rules 95d89260a (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 21365 (60.2%)
- Partly automated (something automated, something blocked): 2970 (8.4%)
- Manual (nothing automated, something blocked): 11136 (31.4%)
- Files: 34482, faces: 35471
- Faces with anything automated: 21904 (61.8%)
- Faces with no abilities, statics or replacements: 2398 (6.8%)
- Faces with abilities, all automated: 18967 (53.5%)
- Faces vetoed by a static or replacement: 2647 (7.5%)
- Abilities supported: 22771 / 36850 (61.8%)
- Spell abilities (SP$) supported: 4639 / 7774 (59.7%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 389 | `targets:none` |
| 308 | `static:count` |
| 246 | `param:ChangeZone.ChangeType` |
| 211 | `param:ChangeZone.DefinedPlayer` |
| 205 | `replacement:remembered` |
| 198 | `valid:Player` |
| 179 | `static-param:Continuous.AddKeyword` |
| 178 | `param:ChangeZone.Chooser` |
| 172 | `expr:DealDamage.NumDmg` |
| 172 | `param:ChangeZone.Hidden` |
| 158 | `trigger:ChaosEnsues` |
| 157 | `static-param:Continuous.EffectZone` |
| 134 | `trigger-param:Phase.IsPresent` |
| 133 | `static-param:Continuous.AddTrigger` |
| 132 | `trigger:remembered` |
| 125 | `duration:Perpetual` |
| 121 | `expr:Token.TokenAmount` |
| 120 | `param:Pump.Duration` |
| 119 | `expr:Draw.NumCards` |
| 119 | `static:mode.Continuous` |
| 116 | `param:ChangeZone.Mandatory` |
| 115 | `defined:Remembered` |
| 110 | `copy:exceptions` |
| 109 | `param:ChangeZone.GainControl` |
| 108 | `static-param:Continuous.Condition` |

## Sole blockers

6721 faces have exactly one blocking reason (fixing it automates the face); 7385 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 26 | `expr:DealDamage.NumDmg` |
| 22 | `expr:Token.TokenAmount` |
| 20 | `api:PermanentCreature` |
| 19 | `targets:many` |
| 18 | `expr:Draw.NumCards` |
| 18 | `expr:GainLife.LifeAmount` |
| 17 | `grants:Abilities` |
| 17 | `targets:none` |
| 14 | `api:Learn` |
| 14 | `static:mode.Continuous` |
| 12 | `api:EachDamage` |
| 10 | `api:Empower` |
| 10 | `condition:after-changezone` |
| 10 | `param:Branch.BranchConditionSVar` |
| 10 | `param:ChangeZone.DefinedPlayer` |
| 10 | `param:ChangeZoneAll.RememberChanged` |
| 10 | `param:RemoveAllAbilities` |
| 9 | `param:Counter.TargetValidTargeting` |
| 9 | `prompt:after-changezone` |
| 8 | `expr:ChangeZone.LibraryPosition` |
| 8 | `expr:DamageAll.NumDmg` |
| 8 | `param:ChangeZone.Tapped` |
| 8 | `param:Charm.CanRepeatModes` |
| 8 | `param:Discard.UnlessType` |
| 8 | `param:PumpAll.ValidTgts` |
| 8 | `pump-param:KW.HIDDEN All creatures able to block CARDNAME do so.` |
| 8 | `unless:payer:Player` |
| 8 | `valid:cmcLEX` |
| 7 | `api:ChangeText` |
| 7 | `api:Earthbend` |
| 7 | `condition:after-dealdamage` |
| 7 | `expr:PutCounter.CounterNum` |
| 7 | `param:ChangeZone.Shuffle` |
| 7 | `pump-param:KW.HIDDEN CARDNAME must be blocked if able.` |
| 7 | `valid:Targeted` |
| 7 | `zone:ChangeZone.Origin.Stack` |
| 6 | `api:AssembleContraption` |
| 6 | `api:DigMultiple` |
| 6 | `expr:DealDamage.DividedAsYouChoose` |
| 6 | `expr:Scry.ScryNum` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 82 | `trigger:SetInMotion` |
| 45 | `trigger:CrankContraption` |
| 44 | `expr:DealDamage.NumDmg` |
| 42 | `expr:Token.TokenAmount` |
| 42 | `trigger-param:Phase.CheckSVar` |
| 41 | `trigger:Always` |
| 35 | `trigger:Specializes` |
| 34 | `api:Connive` |
| 33 | `trigger:Transformed` |
| 32 | `trigger:Mutates` |
| 31 | `expr:PutCounter.CounterNum` |
| 30 | `trigger:UnlockDoor` |
| 29 | `trigger-param:ChangesZone.OptionalDecider` |
| 28 | `trigger:AbilityCast` |
| 27 | `token-param:RememberTokens` |
| 27 | `valid:ControlledBy TriggeredDefendingPlayer` |
| 25 | `trigger-param:ChangesZoneAll.ActivationLimit` |
| 24 | `param:SubAbility` |
| 23 | `expr:Draw.NumCards` |
| 23 | `param:ChangeZone.TargetsWithDefinedController` |
| 23 | `trigger:Exploited` |
| 22 | `expr:GainLife.LifeAmount` |
| 22 | `token-param:ActivationZone` |
| 22 | `trigger:AttackersDeclaredOneTarget` |
| 21 | `attribute:Prepared` |
| 20 | `param:ChangeZone.DefinedPlayer` |
| 20 | `param:Pump.Duration` |
| 20 | `trigger-valid:Card.Self+IsSaddled` |
| 19 | `param:PutCounter.PowerUp` |
| 19 | `trigger:ChaosEnsues` |
| 17 | `api:Earthbend` |
| 17 | `param:Charm.ChoiceRestriction` |
| 17 | `targets:none` |
| 16 | `duration:GainControl` |
| 16 | `expr:LoseLife.LifeAmount` |
| 16 | `param:Branch.BranchConditionSVar` |
| 16 | `param:ChangeZone.Shuffle` |
| 15 | `param:ActivationLimit` |
| 15 | `produced:Chosen` |
| 15 | `trigger-param:ChangesZone.CheckSVar` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 30 | `static-param:Continuous.GainControl` |
| 26 | `static-param:Continuous.AddTrigger` |
| 24 | `static:ReduceCost:amount:X` |
| 22 | `replacement:Moved.ETBTapped` |
| 20 | `static-param:Continuous.CanBlockAmount` |
| 16 | `static:CombatDamageToughness` |
| 15 | `static-param:Continuous.AddType` |
| 13 | `static-param:Continuous.AddStaticAbility` |
| 13 | `static-param:Continuous.Condition` |
| 13 | `static:AssignCombatDamageAsUnblocked` |
| 13 | `static:CantAttack` |
| 13 | `static:CantBlockBy` |
| 12 | `static-param:Continuous.RemoveLandTypes` |
| 12 | `valid:You` |
| 11 | `replacement:DamageDone.DBReplace` |
| 11 | `static-param:Continuous.EffectZone` |
| 11 | `static:CantAttack,CantBlock` |
| 10 | `replacement:DamageDone.Counters` |
| 10 | `replacement:DamageDone.DBRemoveCounters` |
| 10 | `replacement:DamageDone.Prevent` |
| 10 | `replacement:Untap` |
| 10 | `static:IgnoreLandWalk` |
| 10 | `zone:Continuous.AffectedZone.Graveyard` |
| 9 | `count:AffectedX` |
| 9 | `replacement:CreateToken.DBReplace` |
| 9 | `static-param:Continuous.AddHiddenKeyword` |
| 9 | `static-param:Continuous.SetColor` |
| 9 | `static:Panharmonicon` |
| 9 | `type:ChosenType` |
| 8 | `replacement:Moved.DBExile` |
| 8 | `replacement:Moved.Exile` |
| 8 | `static-param:Continuous.AddAbility.DealDamage` |
| 8 | `static-param:Continuous.AddAbility.Mana` |
| 8 | `valid:modified` |
| 8 | `zone:Continuous.AffectedZone.All` |
| 7 | `replacement:CreateToken.TokenReplace` |
| 7 | `replacement:DamageDone.DmgPlus1` |
| 7 | `replacement:DamageDone.DmgTwice` |
| 7 | `replacement:Moved.PayBeforeETB` |
| 7 | `static-param:Continuous.Goad` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 644 | `(trigger)` | `trigger:SetInMotion` 82, `trigger:CrankContraption` 45, `trigger:Always` 41 |
| 585 | `(valid)` | `valid:ControlledBy TriggeredDefendingPlayer` 27, `valid:ThisTurnEntered` 20, `valid:cmcLEX` 17 |
| 474 | `(expr)` | `expr:DealDamage.NumDmg` 70, `expr:Token.TokenAmount` 64, `expr:Draw.NumCards` 41 |
| 453 | `(static)` | `static:ReduceCost:amount:X` 24, `static:mode.Continuous` 20, `static:CombatDamageToughness` 16 |
| 401 | `(trigger-param)` | `trigger-param:Phase.CheckSVar` 42, `trigger-param:ChangesZone.OptionalDecider` 29, `trigger-param:ChangesZoneAll.ActivationLimit` 25 |
| 366 | `(defined)` | `defined:PutCounter.TriggeredSourceLKICopy` 13, `defined:DealDamage.Self` 10, `defined:Mana` 10 |
| 353 | `ChangeZone` | `param:ChangeZone.DefinedPlayer` 30, `param:ChangeZone.TargetsWithDefinedController` 24, `param:ChangeZone.Shuffle` 23 |
| 299 | `(replacement)` | `replacement:Moved.ETBTapped` 22, `replacement:DamageDone.DBReplace` 11, `replacement:DamageDone.Counters` 10 |
| 254 | `(static-param)` | `static-param:Continuous.GainControl` 30, `static-param:Continuous.AddTrigger` 26, `static-param:Continuous.CanBlockAmount` 20 |
| 238 | `(trigger-valid)` | `trigger-valid:Card.Self+IsSaddled` 20, `trigger-valid:Creature.DamagedBy` 14, `trigger-valid:Card.Self+wasCastByYou` 13 |
| 145 | `(pump-param)` | `pump-param:KW.Fear` 18, `pump-param:KW.HIDDEN All creatures able to block CARDNAME do so.` 11, `pump-param:KW.HIDDEN CARDNAME must be blocked if able.` 10 |
| 134 | `(unless)` | `unless:payer:Player` 17, `unless:payer:Targeted` 7, `unless:per-counter` 6 |
| 129 | `(mana-cost)` | `mana-cost:SubCounter<X/STORAGE>` 12, `mana-cost:tapXType<1/Creature>` 8, `mana-cost:SubCounter<1/CHARGE>` 7 |
| 106 | `(token-param)` | `token-param:RememberTokens` 32, `token-param:ActivationZone` 22, `token-param:AttachedTo` 8 |
| 103 | `Pump` | `param:Pump.Duration` 24, `param:Pump.AtEOT` 18, `param:Pump.ConditionCheckSVar` 8 |
| 78 | `(zone)` | `zone:Continuous.AffectedZone.Graveyard` 10, `zone:MakeCard.Battlefield` 9, `zone:ChangeZone.Origin.Hand` 8 |
| 76 | `(targets)` | `targets:none` 34, `targets:many` 32, `targets:Counter.TargetType.Activated` 8 |
| 72 | `PutCounter` | `param:PutCounter.PowerUp` 19, `param:PutCounter.Exhaust` 11, `param:PutCounter.EachFromSource` 10 |
| 62 | `(condition)` | `condition:after-changezone` 14, `condition:after-pump` 8, `condition:after-dealdamage` 7 |
| 59 | `DealDamage` | `param:DealDamage.DamageSource` 13, `param:DealDamage.ConditionCheckSVar` 5, `param:DealDamage.ExcessDamage` 4 |
| 59 | `Draw` | `param:Draw.CheckSVar` 8, `param:Draw.ConditionCheckSVar` 8, `param:Draw.Activation` 6 |
| 50 | `(grants)` | `grants:Abilities` 28, `grants:staticAbilities` 12, `grants:Replacements` 4 |
| 50 | `(prompt)` | `prompt:after-changezone` 14, `prompt:after-sacrifice` 9, `prompt:after-discard` 6 |
| 48 | `Discard` | `param:Discard.UnlessType` 12, `param:Discard.RevealNumber` 10, `param:Discard.AnyNumber` 7 |
| 46 | `(count)` | `count:AffectedX` 9, `count:ValidExile` 5, `count:Devotion` 4 |
| 45 | `(repeat)` | `repeat:LoseLife.LifeAmount.expr` 8, `repeat:DealDamage.NumDmg.expr` 7, `repeat:Sacrifice.Amount.expr` 3 |
| 37 | `Connive` | `api:Connive` 37 |
| 37 | `Dig` | `param:Dig.WithMayLook` 7, `param:Dig.Attacking` 3, `param:Dig.Choser` 3 |
| 35 | `(duration)` | `duration:GainControl` 16, `duration:UntilYourNextEndStep` 5, `duration:AsLongAsControl` 3 |
| 35 | `ChangeZoneAll` | `param:ChangeZoneAll.RememberChanged` 14, `param:ChangeZoneAll.Tapped` 7, `param:ChangeZoneAll.Duration` 3 |
| 32 | `Branch` | `param:Branch.BranchConditionSVar` 26, `param:Branch.ValidTgts` 4, `param:Branch.ActivationLimit` 1 |
| 32 | `Counter` | `param:Counter.TargetValidTargeting` 16, `param:Counter.ConditionPresent` 6, `param:Counter.UnlessResolveSubs` 3 |
| 30 | `(produced)` | `produced:Chosen` 15, `produced:Combo AnyDifferent` 3, `produced:Combo B Chosen` 2 |
| 30 | `Charm` | `param:Charm.ChoiceRestriction` 17, `param:Charm.CanRepeatModes` 8, `param:Charm.Random` 3 |
| 30 | `Destroy` | `param:Destroy.RememberDestroyed` 6, `param:Destroy.Activator` 3, `param:Destroy.TargetsForEachPlayer` 3 |
| 25 | `PumpAll` | `param:PumpAll.ValidTgts` 10, `param:PumpAll.ConditionCheckSVar` 4, `param:PumpAll.ConditionManaSpent` 2 |
| 24 | `(attribute)` | `attribute:Prepared` 21, `attribute:Saddled` 2, `attribute:Plotted` 1 |
| 24 | `Earthbend` | `api:Earthbend` 24 |
| 24 | `Effect` | `param:Effect.TgtZone` 5, `param:Effect.ConditionCheckSVar` 3, `param:Effect.EffectOwner` 3 |
| 24 | `SubAbility` | `param:SubAbility` 24 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 5288 have a spec parser, 5014 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1263 | `Enchant` | `keyword:Enchant.selector` 6 |
| 656 | 625 | `Equip` | `keyword:Equip.selector` 14, `keyword:Equip.cost` 10, `keyword:Equip.reducecost` 7 |
| 479 | 452 | `etbCounter` | `keyword:etbCounter.count` 22, `keyword:etbCounter.condition` 4, `keyword:etbCounter.type` 1 |
| 430 | 166 | `ETBReplacement` | `keyword:ETBReplacement.etbcopy:param:AddSVars` 11, `keyword:ETBReplacement.etbcopy:param:Clone.AddSVars` 11, `keyword:ETBReplacement.etbcopy:param:ChoiceZone` 10, `keyword:ETBReplacement.etbcopy:param:Clone.ChoiceZone` 10 |
| 306 | 306 | `Cycling` |  |
| 241 | 239 | `Kicker` | `keyword:Kicker.cost:unknown:Forage` 1, `keyword:Kicker.cost:unknown:XMin1` 1 |
| 222 | 215 | `Protection` | `keyword:Protection.selector` 7 |
| 218 | 212 | `Flashback` | `keyword:Flashback.field:extra` 6, `keyword:Flashback.cost:unknown:XMin1` 1 |
| 193 | 193 | `Crew` |  |
| 153 | 141 | `Morph` | `keyword:Morph.morph:cost:Reveal` 5, `keyword:Morph.morph:cost:Discard` 2, `keyword:Morph.morph:cost:Return` 2, `keyword:Morph.morph:cost:Sac` 2 |
| 132 | 132 | `Devoid` |  |
| 107 | 107 | `Prowess` |  |
| 106 | 106 | `Convoke` |  |
| 106 | 106 | `TypeCycling` |  |
| 80 | 80 | `Cumulative upkeep` |  |
| 79 | 79 | `Affinity` |  |
| 76 | 30 | `Class` | `keyword:Class.level-trigger` 26, `keyword:Class.gated` 10, `keyword:Class.replacement` 6, `keyword:Class.svar-missing` 4 |
| 72 | 67 | `Suspend` | `keyword:Suspend.shape` 5 |
| 69 | 0 | `Station` | `keyword:Station-threshold` 69 |
| 62 | 62 | `Madness` |  |
| 58 | 58 | `Unearth` |  |
| 55 | 55 | `Foretell` |  |
| 47 | 46 | `Disguise` | `keyword:Disguise.field:extra` 1 |
| 45 | 45 | `Ninjutsu` |  |
| 42 | 42 | `Cascade` |  |
| 40 | 40 | `Buyback` |  |
| 37 | 37 | `Storm` |  |
| 36 | 36 | `Evoke` |  |
| 33 | 32 | `Escape` | `keyword:Escape.escape:exileAmount` 1 |
| 24 | 23 | `Devour` | `keyword:Devour.count` 1 |
| 19 | 19 | `Multikicker` |  |

13135 further `K:` lines (215 keyword names) have no spec parser yet.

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
| 133 | `Double Strike` |
| 133 | `Landwalk` |
| 114 | `Indestructible` |
| 110 | `Hexproof` |
| 79 | `Partner` |
| 63 | `Changeling` |
| 52 | `Echo` |
| 52 | `Partner with` |
| 48 | `StickerSheet` |
| 46 | `Start your engines` |
| 46 | `You may choose not to untap CARDNAME during your untap step.` |
| 45 | `Infect` |

