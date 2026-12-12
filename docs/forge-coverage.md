Generated 2026-12-11 from commander-rules e3d0f6ee8 (FORGE_COVERAGE_SHA) against the Forge cardsfolder. Regenerate with FORGE_CARDSFOLDER, FORGE_COVERAGE_SHA and FORGE_COVERAGE_OUT=docs/forge-coverage.md set, running forge_coverage_test.

## Totals

- Fully automated (no blocking reason; includes faces with nothing to do): 24412 (68.8%)
- Partly automated (something automated, something blocked): 2399 (6.8%)
- Manual (nothing automated, something blocked): 8660 (24.4%)
- Files: 34482, faces: 35471
- Faces with anything automated: 24380 (68.7%)
- Faces with no abilities, statics or replacements: 2398 (6.8%)
- Faces with abilities, all automated: 22014 (62.1%)
- Faces vetoed by a static or replacement: 2110 (5.9%)
- Abilities supported: 25970 / 36875 (70.4%)
- Spell abilities (SP$) supported: 5175 / 7774 (66.6%)

## Top 25 refusal reasons by card face

Every blocking reason counted once per face, whether or not it is the only one. These drive the next slices.

| Faces | Reason |
|---:|---|
| 324 | `targets:none` |
| 158 | `trigger:ChaosEnsues` |
| 150 | `static-param:Continuous.EffectZone` |
| 148 | `static-param:Continuous.AddKeyword` |
| 125 | `duration:Perpetual` |
| 121 | `param:ChangeZone.ChangeType` |
| 121 | `valid:Player` |
| 117 | `replacement:remembered` |
| 111 | `trigger:remembered` |
| 105 | `static:mode.Continuous` |
| 99 | `static-param:Continuous.AddTrigger` |
| 87 | `makecard:name` |
| 84 | `param:ChangeZone.Hidden` |
| 84 | `targets:many` |
| 84 | `trigger:SetInMotion` |
| 83 | `static-param:Continuous.Condition` |
| 79 | `param:ChangeZone.Chooser` |
| 74 | `api:NameCard` |
| 72 | `zone:Continuous.AffectedZone.Stack` |
| 68 | `grants:staticAbilities` |
| 68 | `static-param:Continuous.CheckSVar` |
| 67 | `expr:ChangeZone.ChangeNum` |
| 67 | `trigger-param:Phase.IsPresent` |
| 67 | `zone:ChangeZone.Origin.Library` |
| 65 | `api:ChooseSource` |

## Sole blockers

5675 faces have exactly one blocking reason (fixing it automates the face); 5384 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 22 | `targets:many` |
| 22 | `targets:none` |
| 11 | `api:Empower` |
| 11 | `prompt:after-changezone` |
| 10 | `condition:after-changezone` |
| 10 | `expr:ChangeZone.LibraryPosition` |
| 10 | `param:RemoveAllAbilities` |
| 10 | `prompt:after-discard` |
| 9 | `param:ChangeZone.TargetsWithDefinedController` |
| 9 | `param:Counter.TargetValidTargeting` |
| 9 | `param:PumpAll.ValidTgts` |
| 8 | `condition:after-dealdamage` |
| 8 | `prompt:after-sacrifice` |
| 8 | `pump-param:KW.HIDDEN All creatures able to block CARDNAME do so.` |
| 8 | `static:mode.CantPreventDamage` |
| 8 | `unless:payer:Player` |
| 7 | `api:AssembleContraption` |
| 7 | `api:ChangeText` |
| 7 | `count:Teamwork` |
| 7 | `expr:DealDamage.DividedAsYouChoose` |
| 7 | `param:Branch.BranchConditionSVar` |
| 7 | `param:ChangeZone.DifferentNames` |
| 7 | `pump-param:KW.HIDDEN CARDNAME must be blocked if able.` |
| 7 | `static:mode.Continuous` |
| 7 | `valid:Targeted` |
| 6 | `api:DigMultiple` |
| 6 | `count:IfCastInOwnMainPhase` |
| 6 | `count:LastStateBattlefieldWithFallback` |
| 6 | `defined:ParentTarget` |
| 6 | `expr:ChangeZone.ChangeNum` |
| 6 | `expr:Scry.ScryNum` |
| 6 | `expr:Token.TokenAmount` |
| 6 | `param:ChangeZone.ConditionCheckSVar` |
| 6 | `param:TgtZone` |
| 6 | `repeat:DealDamage.NumDmg.expr` |
| 6 | `valid:NotDefinedTargeted` |
| 6 | `valid:Spell` |
| 5 | `api:AssignGroup` |
| 5 | `condition:after-pump` |
| 5 | `count:Revealed` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 82 | `trigger:SetInMotion` |
| 45 | `trigger:CrankContraption` |
| 36 | `trigger:Specializes` |
| 32 | `trigger:Mutates` |
| 31 | `param:SubAbility` |
| 27 | `trigger:ChaosEnsues` |
| 25 | `attribute:Prepared` |
| 24 | `targets:none` |
| 17 | `param:ActivationLimit` |
| 17 | `targets:many` |
| 15 | `param:ChangeZone.AttachedTo` |
| 15 | `trigger-param:Phase.Revolt` |
| 14 | `api:Draft` |
| 14 | `defined:Mana` |
| 14 | `expr:ChangeZone.ChangeNum` |
| 14 | `static:mode.AssignNoCombatDamage` |
| 14 | `static:mode.Continuous` |
| 14 | `trigger-param:Phase.IsPresent` |
| 14 | `trigger-param:SpellCast.ValidSA` |
| 14 | `trigger:PlaneswalkedTo` |
| 13 | `defined:PutCounter.TriggeredSourceLKICopy` |
| 13 | `param:AtEOT` |
| 13 | `trigger-param:Phase.CheckSVar` |
| 13 | `trigger:RolledDie` |
| 12 | `api:AssembleContraption` |
| 12 | `expr:Token.TokenAmount` |
| 12 | `grants:staticAbilities` |
| 12 | `trigger:DiscardedAll` |
| 12 | `trigger:FullyUnlock` |
| 12 | `trigger:ManaExpend` |
| 12 | `valid:blockingTriggeredAttacker` |
| 11 | `api:PutSticker` |
| 11 | `copy:exceptions` |
| 11 | `delayed:RememberObjects.TriggeredNewCardLKICopy` |
| 11 | `trigger-param:ChangesZone.CheckSVar` |
| 11 | `valid:Mercenary` |
| 11 | `valid:blockingSource` |
| 11 | `valid:sharesCreatureTypeWith` |
| 10 | `count:TriggeredCard$CastTotalManaSpent` |
| 10 | `defined:DealDamage.TriggeredBlockerLKICopy` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 29 | `static-param:Continuous.AddTrigger` |
| 17 | `static-param:Continuous.AddStaticAbility` |
| 14 | `static-param:Continuous.RemoveLandTypes` |
| 13 | `static:AssignCombatDamageAsUnblocked` |
| 13 | `static:CantBlockBy` |
| 13 | `valid:You` |
| 12 | `replacement:DamageDone.Counters` |
| 11 | `static:Panharmonicon` |
| 11 | `zone:Continuous.AffectedZone.Graveyard` |
| 10 | `count:AffectedX` |
| 10 | `replacement:DamageDone.DBRemoveCounters` |
| 10 | `static-param:Continuous.AddHiddenKeyword` |
| 10 | `static-param:Continuous.EffectZone` |
| 10 | `static:IgnoreLandWalk` |
| 10 | `static:ReduceCost:amount:X` |
| 9 | `static-param:Continuous.RemoveAllAbilities` |
| 9 | `static-param:Continuous.SetColor` |
| 9 | `static:CantPreventDamage` |
| 9 | `static:TapPowerValue` |
| 8 | `replacement:Moved.DBExile` |
| 8 | `replacement:Moved.Exile` |
| 8 | `replacement:Moved.PayBeforeETB` |
| 8 | `zone:Continuous.AffectedZone.All` |
| 7 | `replacement:CreateToken.TokenReplace` |
| 7 | `replacement:DamageDone.Prevent` |
| 7 | `static-param:Continuous.AddAbility.DealDamage` |
| 7 | `static-param:Continuous.Goad` |
| 7 | `static-param:Continuous.RemoveKeyword` |
| 7 | `static:CantBlockUnless` |
| 7 | `static:CantPutCounter` |
| 7 | `static:DisableTriggers` |
| 7 | `static:ManaConvert` |
| 7 | `static:OptionalCost` |
| 6 | `count:ValidExile` |
| 6 | `replacement:DamageDone.DBReplace` |
| 6 | `replacement:DamageDone.DmgTwice` |
| 6 | `replacement:Untap` |
| 6 | `static:AlternativeCost:cost:Discard` |
| 6 | `static:AlternativeCost:cost:tapXType` |
| 6 | `valid:ChosenCtrl` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 661 | `(valid)` | `valid:You` 13, `valid:blockingTriggeredAttacker` 12, `valid:Mercenary` 11 |
| 474 | `(trigger)` | `trigger:SetInMotion` 82, `trigger:CrankContraption` 45, `trigger:Specializes` 36 |
| 430 | `(static)` | `static:mode.Continuous` 21, `static:mode.AssignNoCombatDamage` 14, `static:AssignCombatDamageAsUnblocked` 13 |
| 353 | `(defined)` | `defined:Mana` 14, `defined:PutCounter.TriggeredSourceLKICopy` 13, `defined:DealDamage.TriggeredBlockerLKICopy` 10 |
| 311 | `(trigger-param)` | `trigger-param:Phase.Revolt` 15, `trigger-param:Phase.IsPresent` 14, `trigger-param:SpellCast.ValidSA` 14 |
| 310 | `(replacement)` | `replacement:DamageDone.Counters` 12, `replacement:DamageDone.DBRemoveCounters` 10, `replacement:Moved.DBExile` 9 |
| 240 | `ChangeZone` | `param:ChangeZone.AttachedTo` 16, `param:ChangeZone.WithCounters` 15, `param:ChangeZone.ConditionCheckSVar` 14 |
| 198 | `(count)` | `count:AffectedX` 10, `count:TriggeredCard$CastTotalManaSpent` 10, `count:ValidExile` 10 |
| 180 | `(trigger-valid)` | `trigger-valid:Card.!wasCastFromYourHand` 10, `trigger-valid:Card.hasXCost` 7, `trigger-valid:Card.wasCastFromExile` 7 |
| 171 | `(static-param)` | `static-param:Continuous.AddTrigger` 29, `static-param:Continuous.AddStaticAbility` 17, `static-param:Continuous.RemoveLandTypes` 14 |
| 155 | `(expr)` | `expr:ChangeZone.ChangeNum` 20, `expr:Token.TokenAmount` 18, `expr:ChangeZone.LibraryPosition` 17 |
| 144 | `(unless)` | `unless:payer:Player` 18, `unless:per-counter` 7, `unless:cost:Return<1/Land.nonLair/non-Lair land>` 5 |
| 129 | `(pump-param)` | `pump-param:KW.HIDDEN CARDNAME must be blocked if able.` 12, `pump-param:KW.HIDDEN All creatures able to block CARDNAME do so.` 11, `pump-param:KW.Landwalk:Forest` 8 |
| 94 | `(targets)` | `targets:none` 46, `targets:many` 39, `targets:Counter.TargetType.Activated` 8 |
| 83 | `(condition)` | `condition:after-changezone` 15, `condition:after-pump` 10, `condition:after-putcounter` 9 |
| 80 | `(zone)` | `zone:MakeCard.Battlefield` 12, `zone:Continuous.AffectedZone.Graveyard` 11, `zone:ChangeZone.Origin.Hand` 10 |
| 69 | `(prompt)` | `prompt:after-changezone` 18, `prompt:after-sacrifice` 15, `prompt:after-discard` 10 |
| 68 | `(mana-cost)` | `mana-cost:tapXType<1/Creature>` 8, `mana-cost:Mill<1>` 4, `mana-cost:AddCounter<1/LOYALTY>` 3 |
| 53 | `(repeat)` | `repeat:LoseLife.LifeAmount.expr` 9, `repeat:DealDamage.NumDmg.expr` 8, `repeat:Sacrifice.UnlessPayer` 4 |
| 52 | `Pump` | `param:Pump.Activator` 7, `param:Pump.Activation` 6, `param:Pump.CanBlockAmount` 5 |
| 48 | `DealDamage` | `param:DealDamage.ExcessDamage` 4, `param:DealDamage.TargetsWithDefinedController` 4, `param:DealDamage.Activation` 3 |
| 47 | `(token-param)` | `token-param:AtEOT` 8, `token-param:CheckSVar` 6, `token-param:IsPresent` 5 |
| 45 | `Effect` | `param:Effect.RememberObjects.ChosenCard` 7, `param:Effect.TgtZone` 6, `param:Effect.Boon` 5 |
| 42 | `Dig` | `param:Dig.WithMayLook` 10, `param:Dig.Attacking` 4, `param:Dig.Choser` 3 |
| 39 | `Draw` | `param:Draw.Activation` 7, `param:Draw.RememberDrawn` 7, `param:Draw.OptionalDecider` 6 |
| 37 | `ChangeZoneAll` | `param:ChangeZoneAll.Defined` 9, `param:ChangeZoneAll.Tapped` 8, `param:ChangeZoneAll.Shuffle` 5 |
| 31 | `SubAbility` | `param:SubAbility` 31 |
| 30 | `(attribute)` | `attribute:Prepared` 25, `attribute:Plotted` 3, `attribute:Saddled` 2 |
| 30 | `(grants)` | `grants:staticAbilities` 13, `grants:Replacements` 5, `grants:Triggers.targeted` 5 |
| 30 | `PutCounter` | `param:PutCounter.RememberCards` 6, `param:PutCounter.PlayerTurn` 3, `param:PutCounter.RememberPut` 3 |
| 29 | `(delayed)` | `delayed:RememberObjects.TriggeredNewCardLKICopy` 11, `delayed:RememberObjects.TriggeredTargetLKICopy` 5, `delayed:RememberObjects.TriggeredAttackerLKICopy` 4 |
| 29 | `(duration)` | `duration:AsLongAsControl` 5, `duration:Perpetual` 5, `duration:UntilYourNextEndStep` 5 |
| 29 | `Destroy` | `param:Destroy.RememberDestroyed` 7, `param:Destroy.Activator` 3, `param:Destroy.TargetingPlayer` 3 |
| 28 | `Play` | `param:Play.ValidSA` 6, `param:Play.Valid` 5, `param:Play.PlayCost` 4 |
| 26 | `CopyPermanent` | `param:CopyPermanent.TokenAttacking` 6, `param:CopyPermanent.AtEOTTrig` 4, `param:CopyPermanent.RememberTokens` 4 |
| 26 | `Counter` | `param:Counter.TargetValidTargeting` 16, `param:Counter.RememberCountered` 4, `param:Counter.UnlessResolveSubs` 3 |
| 23 | `PumpAll` | `param:PumpAll.ValidTgts` 11, `param:PumpAll.PumpZone` 4, `param:PumpAll.ActivationPhases` 2 |
| 21 | `Discard` | `param:Discard.AnyNumber` 9, `param:Discard.PlayerTurn` 5, `param:Discard.Mode` 4 |
| 19 | `AssembleContraption` | `api:AssembleContraption` 19 |
| 19 | `Branch` | `param:Branch.BranchConditionSVar` 13, `param:Branch.ValidTgts` 4, `param:Branch.ActivationLimit` 1 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 5373 have a spec parser, 5160 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1264 | `Enchant` | `keyword:Enchant.selector` 5 |
| 656 | 626 | `Equip` | `keyword:Equip.selector` 14, `keyword:Equip.cost` 9, `keyword:Equip.reducecost` 7 |
| 479 | 456 | `etbCounter` | `keyword:etbCounter.count` 19, `keyword:etbCounter.condition` 3, `keyword:etbCounter.type` 1 |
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
| 69 | 69 | `Station` |  |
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
| 28 | 13 | `Overload` | `keyword:Overload.api:Animate` 4, `keyword:Overload.param:PumpAll.RememberPumped` 2, `keyword:Overload.param:PutCounterAll.RememberPut` 2, `keyword:Overload.api:CopyPermanent` 1 |
| 25 | 25 | `Exploit` |  |
| 24 | 23 | `Devour` | `keyword:Devour.count` 1 |
| 19 | 19 | `Multikicker` |  |

13050 further `K:` lines (212 keyword names) have no spec parser yet.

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

