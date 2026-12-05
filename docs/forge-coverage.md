## Totals

- Files: 34482, faces: 35471
- Faces with anything automated: 5899 (16.6%)
- Faces with no abilities, statics or replacements: 2475 (7.0%)
- Faces with abilities, all automated: 4231 (11.9%)
- Faces vetoed by a static or replacement: 6583 (18.6%)
- Abilities supported: 5628 / 36319 (15.5%)
- Spell abilities (SP$) supported: 1621 / 7774 (20.9%)

## Sole blockers

12540 faces have exactly one blocking reason (fixing it automates the face); 16225 have two or more. A reason is counted once per face. Counts only, no card names.

### Top 40: Spells (SP$ abilities)

| Faces | Reason |
|---:|---|
| 200 | `api:Effect` |
| 145 | `targets:many` |
| 118 | `api:Dig` |
| 109 | `expr:DealDamage.NumDmg` |
| 92 | `api:Animate` |
| 83 | `api:ChangeZoneAll` |
| 82 | `api:Scry` |
| 75 | `zone:ChangeZone.Origin.Graveyard` |
| 65 | `expr:Token.TokenAmount` |
| 52 | `param:Counter.UnlessCost` |
| 50 | `expr:GainLife.LifeAmount` |
| 45 | `api:CopyPermanent` |
| 45 | `api:DelayedTrigger` |
| 45 | `api:RepeatEach` |
| 38 | `api:AnimateAll` |
| 37 | `api:Surveil` |
| 37 | `expr:Draw.NumCards` |
| 36 | `expr:DamageAll.NumDmg` |
| 35 | `api:GainControl` |
| 34 | `param:Discard.Mode` |
| 28 | `api:Mana` |
| 27 | `prompt:after-draw` |
| 26 | `token-owner:TargetedController` |
| 21 | `api:PreventDamage` |
| 20 | `expr:Pump.NumAtt` |
| 20 | `valid:nonBlack` |
| 19 | `api:Investigate` |
| 19 | `api:UntapAll` |
| 18 | `api:Proliferate` |
| 18 | `api:Repeat` |
| 16 | `api:CopySpellAbility` |
| 15 | `api:Regenerate` |
| 15 | `defined:DealDamage.TargetedController` |
| 15 | `defined:LoseLife.TargetedController` |
| 15 | `param:DealDamage.ReplaceDyingDefined` |
| 14 | `api:Amass` |
| 14 | `api:Branch` |
| 14 | `api:PermanentCreature` |
| 14 | `api:RollDice` |
| 13 | `api:DigUntil` |

### Top 40: Activated abilities and triggers (A: non-SP, T:)

| Faces | Reason |
|---:|---|
| 985 | `api:Mana` |
| 786 | `trigger:Attacks` |
| 554 | `trigger:DamageDone` |
| 538 | `trigger:SpellCast` |
| 239 | `api:Effect` |
| 204 | `targets:none` |
| 150 | `api:Regenerate` |
| 141 | `api:Animate` |
| 135 | `zone:ChangeZone.Origin.Graveyard` |
| 114 | `api:Dig` |
| 111 | `trigger:DamageDoneOnce` |
| 106 | `trigger:AttackersDeclared` |
| 100 | `trigger:TurnFaceUp` |
| 98 | `expr:DealDamage.NumDmg` |
| 92 | `trigger:AttackerBlocked` |
| 84 | `trigger:Drawn` |
| 82 | `trigger:SetInMotion` |
| 73 | `trigger:Taps` |
| 70 | `api:Scry` |
| 70 | `trigger:BecomesTarget` |
| 70 | `trigger:ChangesZoneAll` |
| 64 | `expr:Token.TokenAmount` |
| 63 | `expr:GainLife.LifeAmount` |
| 61 | `api:PreventDamage` |
| 60 | `trigger:LifeGained` |
| 56 | `api:ImmediateTrigger` |
| 56 | `api:SetState` |
| 56 | `prompt:after-draw` |
| 56 | `trigger:Cycled` |
| 53 | `api:Surveil` |
| 53 | `trigger:AttackerBlockedByCreature` |
| 51 | `trigger:Sacrificed` |
| 49 | `api:GainControl` |
| 49 | `trigger:Discarded` |
| 48 | `targets:many` |
| 47 | `param:ChangeZone.Duration` |
| 45 | `api:ChangeZoneAll` |
| 45 | `trigger:CrankContraption` |
| 41 | `api:CopyPermanent` |
| 41 | `trigger-param:Phase.CheckSVar` |

### Top 40: Statics and replacements (whole face vetoed)

| Faces | Reason |
|---:|---|
| 230 | `static:ReduceCost` |
| 189 | `static-param:Continuous.AffectedDefined` |
| 171 | `static:CantBlockBy` |
| 69 | `static:AlternativeCost` |
| 52 | `static:CantBlock` |
| 45 | `static:CantAttack` |
| 45 | `static:MustAttack` |
| 44 | `static-param:Continuous.AddAbility` |
| 44 | `static-param:Continuous.IsPresent` |
| 40 | `static-param:Continuous.Condition` |
| 40 | `static:RaiseCost` |
| 36 | `static-param:Continuous.AddTrigger` |
| 35 | `replacement:DamageDone.Prevent` |
| 31 | `static:CantBeCast` |
| 25 | `static:CantAttack,CantBlock` |
| 25 | `static:CastWithFlash` |
| 24 | `replacement:Untap` |
| 24 | `static:MinMaxBlocker` |
| 22 | `replacement:Moved.LandTapped` |
| 21 | `replacement:DamageDone.DmgTwice` |
| 21 | `static:OptionalAttackCost` |
| 18 | `static:CanAttackDefender` |
| 17 | `static:Panharmonicon` |
| 16 | `replacement:DamageDone.DBReplace` |
| 16 | `replacement:Moved.ETBTapped` |
| 15 | `replacement:Moved.Exile` |
| 14 | `static-param:Continuous.CanBlockAmount` |
| 14 | `static:CantAttackUnless` |
| 13 | `static:CantTarget` |
| 13 | `valid:Sliver` |
| 12 | `static-param:Continuous.AddKeyword` |
| 12 | `static-param:Continuous.AddType` |
| 12 | `static:CantAttack,CantBlock,CantBeActivated` |
| 12 | `static:CantBeActivated` |
| 10 | `replacement:AddCounter.AddOneMoreCounters` |
| 10 | `replacement:Moved.DBTap` |
| 9 | `replacement:DamageDone.Counters` |
| 9 | `static:AssignCombatDamageAsUnblocked` |
| 9 | `static:IgnoreLandWalk` |
| 8 | `count:CardCounters` |

### Sole blockers grouped by effect API

Spells, abilities, triggers and statics combined; grouped by the API named in the reason.

| Faces | API | Reasons |
|---:|---|---|
| 3567 | `(trigger)` | `trigger:Attacks` 786, `trigger:DamageDone` 554, `trigger:SpellCast` 538 |
| 1013 | `Mana` | `api:Mana` 1013 |
| 959 | `(static)` | `static:ReduceCost` 230, `static:CantBlockBy` 171, `static:AlternativeCost` 69 |
| 713 | `(expr)` | `expr:DealDamage.NumDmg` 207, `expr:Token.TokenAmount` 129, `expr:GainLife.LifeAmount` 113 |
| 503 | `(valid)` | `valid:nonBlack` 37, `valid:StrictlyOther` 34, `valid:wasDealtDamageThisTurn` 22 |
| 439 | `Effect` | `api:Effect` 439 |
| 426 | `(static-param)` | `static-param:Continuous.AffectedDefined` 189, `static-param:Continuous.AddAbility` 44, `static-param:Continuous.IsPresent` 44 |
| 402 | `(targets)` | `targets:none` 204, `targets:many` 193, `targets:Counter.TargetType.Activated` 5 |
| 339 | `(replacement)` | `replacement:DamageDone.Prevent` 35, `replacement:Untap` 24, `replacement:Moved.LandTapped` 22 |
| 233 | `Animate` | `api:Animate` 233 |
| 232 | `Dig` | `api:Dig` 232 |
| 213 | `(zone)` | `zone:ChangeZone.Origin.Graveyard` 210, `zone:Counter.Destination.TopOfLibrary` 2, `zone:ChangeZone.Origin.Exile` 1 |
| 196 | `(defined)` | `defined:PutCounter.Targeted` 27, `defined:Draw.TriggeredCardController` 23, `defined:PutCounter.You` 19 |
| 165 | `Regenerate` | `api:Regenerate` 165 |
| 159 | `(trigger-param)` | `trigger-param:Phase.CheckSVar` 41, `trigger-param:ChangesZone.CheckSVar` 27, `trigger-param:ChangesZone.IsPresent` 21 |
| 152 | `Scry` | `api:Scry` 152 |
| 128 | `ChangeZoneAll` | `api:ChangeZoneAll` 128 |
| 118 | `(trigger-valid)` | `trigger-valid:Card.Self+kicked` 24, `trigger-valid:Creature.DamagedBy` 7, `trigger-valid:Creature.YouCtrl+!token` 5 |
| 97 | `(pump-param)` | `pump-param:KW.HIDDEN CARDNAME can't block.` 20, `pump-param:KW.HIDDEN CARDNAME's power and toughness are switched` 10, `pump-param:KW.HIDDEN CARDNAME must be blocked if able.` 8 |
| 90 | `Surveil` | `api:Surveil` 90 |
| 88 | `(prompt)` | `prompt:after-draw` 83, `prompt:after-sacrifice` 3, `prompt:after-changezone` 1 |
| 86 | `CopyPermanent` | `api:CopyPermanent` 86 |
| 84 | `GainControl` | `api:GainControl` 84 |
| 83 | `Counter` | `param:Counter.UnlessCost` 68, `param:Counter.TargetValidTargeting` 13, `param:Counter.ConditionCheckSVar` 1 |
| 82 | `PreventDamage` | `api:PreventDamage` 82 |
| 71 | `RepeatEach` | `api:RepeatEach` 71 |
| 66 | `DelayedTrigger` | `api:DelayedTrigger` 66 |
| 66 | `Pump` | `param:Pump.ActivationZone` 19, `param:Pump.SorcerySpeed` 14, `param:Pump.Duration` 11 |
| 62 | `ChangeZone` | `param:ChangeZone.Duration` 47, `param:ChangeZone.Shuffle` 3, `param:ChangeZone.PlayerTurn` 2 |
| 62 | `Discard` | `param:Discard.Mode` 46, `param:Discard.SorcerySpeed` 10, `param:Discard.PlayerTurn` 3 |
| 61 | `SetState` | `api:SetState` 61 |
| 59 | `AnimateAll` | `api:AnimateAll` 59 |
| 59 | `ImmediateTrigger` | `api:ImmediateTrigger` 59 |
| 55 | `(token-owner)` | `token-owner:TargetedController` 28, `token-owner:TriggeredCardController` 21, `token-owner:Player` 3 |
| 52 | `Draw` | `param:Draw.ValidTgts` 17, `param:Draw.CheckSVar` 6, `param:Draw.ReduceCost` 6 |
| 46 | `(token-param)` | `token-param:AtEOT` 13, `token-param:ActivationZone` 7, `token-param:AttachedTo` 5 |
| 44 | `Branch` | `api:Branch` 44 |
| 43 | `Proliferate` | `api:Proliferate` 43 |
| 42 | `CopySpellAbility` | `api:CopySpellAbility` 42 |
| 38 | `DealDamage` | `param:DealDamage.ReplaceDyingDefined` 15, `param:DealDamage.ActivationZone` 5, `param:DealDamage.SorcerySpeed` 3 |

## Keyword lines (`K:`)

18627 `K:` lines on 14633 faces; 3425 have a spec parser, 3109 of those parse completely. Informational: these never veto a face or count toward the automated totals.

| Lines | Parsed | Keyword | Parser reasons |
|---:|---:|---|---|
| 1269 | 1251 | `Enchant` | `keyword:Enchant.selector` 18 |
| 656 | 620 | `Equip` | `keyword:Equip.selector` 19, `keyword:Equip.cost` 10, `keyword:Equip.reducecost` 7 |
| 479 | 226 | `etbCounter` | `keyword:etbCounter.count` 168, `keyword:etbCounter.condition` 84, `keyword:etbCounter.type` 1 |
| 306 | 306 | `Cycling` |  |
| 241 | 239 | `Kicker` | `keyword:Kicker.cost:unknown:Forage` 1, `keyword:Kicker.cost:unknown:XMin1` 1 |
| 218 | 212 | `Flashback` | `keyword:Flashback.field:extra` 6, `keyword:Flashback.cost:unknown:XMin1` 1 |
| 106 | 106 | `TypeCycling` |  |
| 58 | 58 | `Unearth` |  |
| 40 | 40 | `Buyback` |  |
| 33 | 32 | `Escape` | `keyword:Escape.escape:exileAmount` 1 |
| 19 | 19 | `Multikicker` |  |

15202 further `K:` lines (242 keyword names) have no spec parser yet.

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
| 430 | `ETBReplacement` |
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

