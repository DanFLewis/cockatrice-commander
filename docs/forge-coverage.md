Generated 2026-12-08 from commander-rules f97208904 (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 22529 (63.5%)
- Partly automated (something automated, something blocked): 2715 (7.7%)
- Manual (nothing automated, something blocked): 10227 (28.8%)
- Files: 34482, faces: 35471
- Faces with anything automated: 22813 (64.3%)
- Faces with no abilities, statics or replacements: 2398 (6.8%)
- Faces with abilities, all automated: 20131 (56.8%)
- Faces vetoed by a static or replacement: 2457 (6.9%)
- Abilities supported: 23950 / 36850 (65.0%)
- Spell abilities (SP$) supported: 4827 / 7774 (62.1%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 391 | `targets:none` |
| 308 | `static:count` |
| 247 | `param:ChangeZone.ChangeType` |
| 206 | `replacement:remembered` |
| 200 | `valid:Player` |
| 180 | `static-param:Continuous.AddKeyword` |
| 178 | `param:ChangeZone.Chooser` |
| 173 | `param:ChangeZone.Hidden` |
| 167 | `expr:DealDamage.NumDmg` |
| 158 | `trigger:ChaosEnsues` |
| 155 | `static-param:Continuous.EffectZone` |
| 135 | `param:ChangeZone.DefinedPlayer` |
| 132 | `trigger:remembered` |
| 129 | `trigger-param:Phase.IsPresent` |
| 125 | `duration:Perpetual` |
| 125 | `static-param:Continuous.AddTrigger` |
| 121 | `param:Pump.Duration` |
| 119 | `static:mode.Continuous` |
| 116 | `param:ChangeZone.Mandatory` |
| 115 | `defined:Remembered` |
| 110 | `expr:Token.TokenAmount` |
| 108 | `param:ChangeZone.GainControl` |
| 107 | `static-param:Continuous.Condition` |
| 105 | `expr:Draw.NumCards` |
| 103 | `param:Pump.PumpZone` |

## Sole blockers

6050 faces have exactly one blocking reason (fixing it automates the face); 6892 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 25 | `expr:DealDamage.NumDmg` |
| 21 | `expr:Token.TokenAmount` |
| 20 | `api:PermanentCreature` |
| 20 | `targets:many` |
| 18 | `expr:Draw.NumCards` |
| 17 | `targets:none` |
| 16 | `static:mode.Continuous` |
| 14 | `expr:GainLife.LifeAmount` |
| 10 | `api:Empower` |
| 10 | `condition:after-changezone` |
| 10 | `param:ChangeZoneAll.RememberChanged` |
| 10 | `param:RemoveAllAbilities` |
| 9 | `param:Counter.TargetValidTargeting` |
| 9 | `param:PumpAll.ValidTgts` |
| 9 | `prompt:after-changezone` |
| 8 | `expr:ChangeZone.LibraryPosition` |
| 8 | `param:ChangeZone.TargetsWithDefinedController` |
| 8 | `param:Charm.CanRepeatModes` |
| 8 | `param:Discard.UnlessType` |
| 8 | `pump-param:KW.HIDDEN All creatures able to block CARDNAME do so.` |
| 8 | `unless:payer:Player` |
| 7 | `api:ChangeText` |
| 7 | `api:Earthbend` |
| 7 | `condition:after-dealdamage` |
| 7 | `expr:DamageAll.NumDmg` |
| 7 | `param:Branch.BranchConditionSVar` |
| 7 | `param:ChangeZone.DifferentNames` |
| 7 | `pump-param:KW.HIDDEN CARDNAME must be blocked if able.` |
| 7 | `static:mode.CantPreventDamage` |
| 7 | `valid:Targeted` |
| 7 | `zone:ChangeZone.Origin.Stack` |
| 6 | `api:AssembleContraption` |
| 6 | `api:DigMultiple` |
| 6 | `expr:DealDamage.DividedAsYouChoose` |
| 6 | `expr:PutCounter.CounterNum` |
| 6 | `expr:Scry.ScryNum` |
| 6 | `param:ChangeZone.WithCountersType` |
| 6 | `param:Counter.ConditionPresent` |
| 6 | `param:DealDamage.DamageSource` |
| 6 | `param:TgtZone` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 82 | `trigger:SetInMotion` |
| 45 | `trigger:CrankContraption` |
| 42 | `trigger:Always` |
| 41 | `expr:DealDamage.NumDmg` |
| 35 | `trigger-param:Phase.CheckSVar` |
| 35 | `trigger:Specializes` |
| 34 | `expr:Token.TokenAmount` |
| 32 | `trigger:Mutates` |
| 28 | `trigger:AbilityCast` |
| 27 | `valid:ControlledBy TriggeredDefendingPlayer` |
| 26 | `param:SubAbility` |
| 25 | `expr:PutCounter.CounterNum` |
| 23 | `attribute:Prepared` |
| 23 | `trigger:Exploited` |
| 22 | `param:Pump.Duration` |
| 22 | `trigger:ChaosEnsues` |
| 21 | `expr:Draw.NumCards` |
| 20 | `param:PutCounter.PowerUp` |
| 18 | `api:Earthbend` |
| 18 | `expr:GainLife.LifeAmount` |
| 18 | `targets:none` |
| 17 | `param:PutCounter.EachFromSource` |
| 16 | `expr:LoseLife.LifeAmount` |
| 16 | `param:ChangeZone.GainControl` |
| 16 | `targets:many` |
| 15 | `param:ActivationLimit` |
| 15 | `param:ChangeZone.Attacking` |
| 14 | `api:Draft` |
| 14 | `trigger-valid:Creature.DamagedBy` |
| 14 | `trigger:PlaneswalkedTo` |
| 13 | `defined:PutCounter.TriggeredSourceLKICopy` |
| 13 | `param:ChangeZone.AttachedTo` |
| 13 | `param:Mana.PersistentMana` |
| 13 | `trigger-param:Phase.Revolt` |
| 12 | `api:AssembleContraption` |
| 12 | `mana-cost:SubCounter<X/STORAGE>` |
| 12 | `param:ChangeZone.WithCounters` |
| 12 | `trigger-param:ChangesZone.CheckSVar` |
| 12 | `trigger-param:Phase.IsPresent` |
| 12 | `trigger:FullyUnlock` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 24 | `static-param:Continuous.AddTrigger` |
| 20 | `static-param:Continuous.CanBlockAmount` |
| 17 | `static:ReduceCost:amount:X` |
| 16 | `static:CombatDamageToughness` |
| 15 | `static-param:Continuous.AddStaticAbility` |
| 15 | `static-param:Continuous.AddType` |
| 14 | `static-param:Continuous.Condition` |
| 14 | `static-param:Continuous.RemoveLandTypes` |
| 14 | `static:CantAttack` |
| 13 | `static:AssignCombatDamageAsUnblocked` |
| 13 | `static:CantBlockBy` |
| 12 | `replacement:DamageDone.DBReplace` |
| 12 | `valid:You` |
| 11 | `zone:Continuous.AffectedZone.Graveyard` |
| 10 | `replacement:DamageDone.Counters` |
| 10 | `replacement:DamageDone.DBRemoveCounters` |
| 10 | `replacement:Untap` |
| 10 | `static-param:Continuous.AddHiddenKeyword` |
| 10 | `static-param:Continuous.EffectZone` |
| 10 | `static:IgnoreLandWalk` |
| 10 | `static:Panharmonicon` |
| 9 | `count:AffectedX` |
| 9 | `static-param:Continuous.SetColor` |
| 9 | `static:CantPreventDamage` |
| 8 | `replacement:DamageDone.Prevent` |
| 8 | `replacement:Moved.DBExile` |
| 8 | `replacement:Moved.Exile` |
| 8 | `static-param:Continuous.AddAbility.DealDamage` |
| 8 | `static:CantAttack,CantBlock` |
| 8 | `static:MayPlay:mayplay:limit` |
| 8 | `valid:modified` |
| 8 | `zone:Continuous.AffectedZone.All` |
| 7 | `replacement:CreateToken.TokenReplace` |
| 7 | `replacement:DamageDone.DmgPlus1` |
| 7 | `replacement:Moved.PayBeforeETB` |
| 7 | `static-param:Continuous.AddAbility.Mana` |
| 7 | `static-param:Continuous.Goad` |
| 7 | `static-param:Continuous.RemoveAllAbilities` |
| 7 | `static-param:Continuous.RemoveKeyword` |
| 7 | `static:CantBlockUnless` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 569 | `(valid)` | `valid:ControlledBy TriggeredDefendingPlayer` 27, `valid:modified` 17, `valid:You` 12 |
| 559 | `(trigger)` | `trigger:SetInMotion` 82, `trigger:CrankContraption` 45, `trigger:Always` 42 |
| 450 | `(static)` | `static:mode.Continuous` 22, `static:ReduceCost:amount:X` 17, `static:CombatDamageToughness` 16 |
| 435 | `(expr)` | `expr:DealDamage.NumDmg` 66, `expr:Token.TokenAmount` 55, `expr:Draw.NumCards` 39 |
| 386 | `(defined)` | `defined:PutCounter.TriggeredSourceLKICopy` 13, `defined:DealDamage.Self` 10, `defined:Goad` 10 |
| 303 | `(trigger-param)` | `trigger-param:Phase.CheckSVar` 35, `trigger-param:Phase.Revolt` 13, `trigger-param:ChangesZone.CheckSVar` 12 |
| 291 | `ChangeZone` | `param:ChangeZone.GainControl` 18, `param:ChangeZone.Attacking` 15, `param:ChangeZone.ConditionCheckSVar` 15 |
| 281 | `(replacement)` | `replacement:DamageDone.DBReplace` 12, `replacement:DamageDone.Counters` 10, `replacement:DamageDone.DBRemoveCounters` 10 |
| 225 | `(static-param)` | `static-param:Continuous.AddTrigger` 24, `static-param:Continuous.CanBlockAmount` 20, `static-param:Continuous.AddStaticAbility` 15 |
| 200 | `(trigger-valid)` | `trigger-valid:Creature.DamagedBy` 14, `trigger-valid:Card.!wasCastFromYourHand` 10, `trigger-valid:Card.YouCtrl,Emblem.YouCtrl` 9 |
| 136 | `(unless)` | `unless:payer:Player` 18, `unless:payer:Targeted` 7, `unless:per-counter` 6 |
| 129 | `(mana-cost)` | `mana-cost:SubCounter<X/STORAGE>` 12, `mana-cost:tapXType<1/Creature>` 8, `mana-cost:SubCounter<1/CHARGE>` 7 |
| 116 | `(pump-param)` | `pump-param:KW.HIDDEN All creatures able to block CARDNAME do so.` 11, `pump-param:KW.HIDDEN CARDNAME must be blocked if able.` 10, `pump-param:KW.Landwalk:Forest` 8 |
| 90 | `Pump` | `param:Pump.Duration` 26, `param:Pump.ConditionCheckSVar` 8, `param:Pump.Activator` 7 |
| 85 | `(zone)` | `zone:Continuous.AffectedZone.Graveyard` 11, `zone:ChangeZone.Origin.Hand` 10, `zone:MakeCard.Battlefield` 10 |
| 81 | `(targets)` | `targets:many` 36, `targets:none` 35, `targets:Counter.TargetType.Activated` 8 |
| 80 | `PutCounter` | `param:PutCounter.PowerUp` 20, `param:PutCounter.EachFromSource` 17, `param:PutCounter.Exhaust` 11 |
| 65 | `(condition)` | `condition:after-changezone` 14, `condition:after-pump` 9, `condition:after-dealdamage` 7 |
| 60 | `Draw` | `param:Draw.CheckSVar` 8, `param:Draw.ConditionCheckSVar` 8, `param:Draw.RememberDrawn` 7 |
| 59 | `DealDamage` | `param:DealDamage.DamageSource` 13, `param:DealDamage.ConditionCheckSVar` 4, `param:DealDamage.ExcessDamage` 4 |
| 51 | `(prompt)` | `prompt:after-changezone` 14, `prompt:after-sacrifice` 9, `prompt:after-discard` 6 |
| 51 | `(token-param)` | `token-param:RememberTokens` 8, `token-param:AtEOT` 7, `token-param:CheckSVar` 6 |
| 47 | `Discard` | `param:Discard.UnlessType` 12, `param:Discard.RevealNumber` 10, `param:Discard.AnyNumber` 8 |
| 46 | `(repeat)` | `repeat:LoseLife.LifeAmount.expr` 9, `repeat:DealDamage.NumDmg.expr` 7, `repeat:Sacrifice.Amount.expr` 3 |
| 37 | `Dig` | `param:Dig.WithMayLook` 7, `param:Dig.Attacking` 3, `param:Dig.Choser` 3 |
| 36 | `(count)` | `count:AffectedX` 9, `count:ValidExile` 5, `count:DungeonsCompleted` 2 |
| 36 | `ChangeZoneAll` | `param:ChangeZoneAll.RememberChanged` 14, `param:ChangeZoneAll.Tapped` 7, `param:ChangeZoneAll.Defined` 3 |
| 34 | `Counter` | `param:Counter.TargetValidTargeting` 16, `param:Counter.ConditionPresent` 6, `param:Counter.RememberCountered` 4 |
| 32 | `Destroy` | `param:Destroy.RememberDestroyed` 7, `param:Destroy.Activator` 3, `param:Destroy.TargetsForEachPlayer` 3 |
| 28 | `(grants)` | `grants:staticAbilities` 12, `grants:Abilities.mana` 4, `grants:Replacements` 4 |
| 27 | `PumpAll` | `param:PumpAll.ValidTgts` 11, `param:PumpAll.ConditionCheckSVar` 4, `param:PumpAll.ActivationPhases` 2 |
| 26 | `(attribute)` | `attribute:Prepared` 23, `attribute:Saddled` 2, `attribute:Plotted` 1 |
| 26 | `Mana` | `param:Mana.PersistentMana` 13, `param:Mana.RestrictValid` 8, `param:Mana.ConditionCheckSVar` 3 |
| 26 | `SubAbility` | `param:SubAbility` 26 |
| 25 | `(duration)` | `duration:AsLongAsControl` 5, `duration:UntilYourNextEndStep` 5, `duration:AsLongAsInPlay` 4 |
| 25 | `Earthbend` | `api:Earthbend` 25 |
| 25 | `Effect` | `param:Effect.TgtZone` 5, `param:Effect.ConditionCheckSVar` 3, `param:Effect.EffectOwner` 3 |
| 22 | `Branch` | `param:Branch.BranchConditionSVar` 16, `param:Branch.ValidTgts` 4, `param:Branch.ActivationLimit` 1 |
| 21 | `(delayed)` | `delayed:RememberObjects.TriggeredNewCardLKICopy` 9, `delayed:RememberObjects.TriggeredTargetLKICopy` 5, `delayed:ChangesZone.Origin` 1 |
| 21 | `Play` | `param:Play.Valid` 9, `param:Play.ValidSA` 4, `param:Play.WithoutManaCost` 3 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 5320 have a spec parser, 5048 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1263 | `Enchant` | `keyword:Enchant.selector` 6 |
| 656 | 626 | `Equip` | `keyword:Equip.selector` 14, `keyword:Equip.cost` 9, `keyword:Equip.reducecost` 7 |
| 479 | 452 | `etbCounter` | `keyword:etbCounter.count` 22, `keyword:etbCounter.condition` 4, `keyword:etbCounter.type` 1 |
| 430 | 167 | `ETBReplacement` | `keyword:ETBReplacement.etbcopy:param:AddSVars` 11, `keyword:ETBReplacement.etbcopy:param:Clone.AddSVars` 11, `keyword:ETBReplacement.etbcopy:param:ChoiceZone` 10, `keyword:ETBReplacement.etbcopy:param:Clone.ChoiceZone` 10 |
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
| 32 | 32 | `Saddle` |  |
| 24 | 23 | `Devour` | `keyword:Devour.count` 1 |
| 19 | 19 | `Multikicker` |  |

13103 further `K:` lines (214 keyword names) have no spec parser yet.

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

