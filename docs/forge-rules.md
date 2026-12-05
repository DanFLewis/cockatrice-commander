# Forge card scripts on the server

Status: design agreed, first slice in progress on branch `forge-rules` (based on `commander-rules-2`).

## Goal

Servatrice automates card effects by interpreting [Forge](https://github.com/Card-Forge/forge) card
scripts. Play stays rules-assisted: anything the interpreter does not fully understand stays manual,
and players can always act by hand.

## Licensing and data

Forge is GPL-3. Its scripts are **not** vendored or committed here. An operator points the server at a
local checkout of `forge-gui/res/cardsfolder` and it reads the scripts at runtime. Test fixtures are
made-up cards written in Forge's syntax, not copies of Forge scripts.

Getting the data (shallow, sparse, about 25 MB / 34.5k files):

```
git clone --depth 1 --filter=blob:none --sparse https://github.com/Card-Forge/forge.git forge-cards
cd forge-cards && git sparse-checkout set forge-gui/res/cardsfolder
```

## Why interpret the scripts in C++

- **Not a Forge sidecar.** Forge's engine has to own the whole game state (mana, priority, stack).
  Players here move cards freely (`cmdMoveCard`), and those moves can't be synced back into it.
- **Not a hand-written effect set.** That would throw away 34k scripts of card data.
- So the server interprets the script DSL directly, behind a short whitelist of supported effect types
  that grows over time, driven by the coverage tool.

## Decisions

| Topic | Decision |
|---|---|
| Opt-in | A separate game flag, "Automate card effects", independent of Commander rules. It needs a `Command_CreateGame`/`ServerInfo_Game` field and a webatrice toggle. With no cardsfolder configured, creating a game with the flag is **refused**, never silently ignored. |
| P/T | Server computes, players can override. Each card keeps the script's base P/T, the computed P/T, and an optional manual override. Computed = base + P/T counters (real card counters) + additive static bonuses, which all commute in layer 7c. A player's manual P/T edit sets a sticky override that recomputes never touch until the player clears it. A card touched by anything non-additive (copy/clone, face-down 2/2, "base P/T becomes X", switch) drops to manual rather than show a wrong number. Tokens have no script, so their base is the client's value. |
| Resolving | An explicit resolve command and button. Moving a card by hand never runs an effect. Triggers (e.g. ETB) are detected and **offered** to their controller as a pending item to confirm or dismiss; they never auto-run. |
| Coverage | Per ability chain. An ability is automated when everything its `SubAbility$`/`Execute$`/SVar chain uses is supported. The whole card stays manual only if it has an unsupported `S:` or `R:` line, because those change the game state continuously. (The checker follows `SubAbility$` today; `Execute$` matters once triggers are supported.) |
| Hidden info | Anything that reads a hidden zone (`PeekAndReveal`, library searches, `Dig`) is unsupported until it goes through the existing private-reveal paths (`cmdRevealCards`, zone visibility) and that is reviewed. |
| Undo | Each Resolve emits one batch of ordinary game events and can be undone as a unit ("undo last resolve"). |
| Drift | No shadow rules state. Statics are recomputed from the live board after every command, so manual actions can't desync automation. |

## Script format (what the parser handles)

- One `Key:Value` per line, split on the **first** colon only (`SVar:X:Count$...` has more).
- Card keys: `Name`, `ManaCost`, `Types`, `PT`, `Loyalty`, `Colors`, `K` (keywords), `A` (spells and
  activated abilities), `T` (triggers), `S` (statics), `R` (replacements), `SVar`, `Oracle`, and
  `ALTERNATE` + `AlternateMode` for multi-face cards (split, transform, adventure, MDFC).
- Ability lines are ` | `-separated `Key$ Value` pairs. The first pair names the kind: `SP$`/`AB$`/`DB$`
  plus an API type (`DealDamage`, `Draw`, ...), or `Mode$` for triggers and statics, or `Event$` for
  replacements. `SubAbility$`/`Execute$` reference SVars.
- **Ignored when judging support** (they don't change what a card does): AI hints (`AILogic$`, `AI:`
  lines, `DeckHints`, `DeckNeeds`, AI-only SVars such as `PlayMain1`, `BuffedBy`), and text-only keys
  (`SpellDescription$`, `StackDescription$`, other `*Description$`, `TgtPrompt$`).
- Names: the index is keyed by each face's `Name:`, not the file name (transform cards are filed
  as `front_back.txt`). Split cards are also indexed under the joined Cockatrice name ("Fire // Ice").
  The server needs a per-card face state to know which face's script applies.

## Architecture

- `libcockatrice_rules` (new, Qt Core only, builds in a server-only configure):
  - `CardScript` / `CardScriptParser`: the parsed form of one script.
  - `CardScriptLibrary`: indexes a cardsfolder by face name at startup and parses a card fully the
    first time it is used, then caches it.
  - `Support`: decides per ability chain (and per card, for `S:`/`R:`) what is supported, and names
    what is not.
  - `ValidSelector`: evaluates `Valid...` expressions (`Creature.OppCtrl`, `Card.Self`,
    `Creature.ChosenType+YouCtrl`, comma = or) against a small `RulesCardView` interface. It serves
    anthems (`Affected$`), targets (`ValidTgts$`), wipes (`ValidCards$`), triggers (`ValidCard$`) and
    later the client's valid-target highlighting.
- Server adapter, in `libcockatrice_network/.../server/remote/game`: implements `RulesCardView` over
  `Server_Card` and zones and runs effects through the existing primitives (move card, set counter,
  set card attribute), so clients see ordinary events. `Server_Card` needs new state for this: base
  P/T, manual override, face state, and later chosen type and remembered objects.
- **Prompt protocol:** a server-to-player request with a player response, for choices the scripts
  ask for: a choice of type or color (`ChooseType`), "you may", picking targets, and dividing amounts
  (`DividedAsYouChoose`). Banner-style cards, Delver and Fire // Ice all need it.
- **Targets:** arrows the caster drew from the spell are used only for single-target spells. They
  are read and checked against `ValidTgts$` at Resolve; an illegal or missing target refuses the
  resolve with a reason. Arrows have no order, amounts or target slots, and are deleted when cards
  move or the phase changes, so multi-target and divided spells go through the prompt protocol.
- **Coverage tool:** an opt-in test (set `FORGE_CARDSFOLDER`) parses the whole corpus and reports
  support per card, per ability and per whitelisted API, ranked by unknown API types and parameters.
  That ranking is the work queue. Planned: weight it by how often cards see play in Commander, not
  just corpus frequency.

## Build order

1. Parser + library + tests on fixtures. *(done)*
2. Coverage tool. If per-ability support for the step 3 and 5 effects is low, stop and rethink.
   *(done; whitelisted APIs are 14-47% supported per chain, blocked mostly by `Cleanup`, `NoRegen`,
   `TargetMin`/`TargetMax` and integer-only amounts)*
3. Opt-in flag, server cardsfolder config key, and Resolve for spells with no targets:
   DestroyAll, Draw, GainLife/LoseLife.
   *(done; `game/forge_cardsfolder` in servatrice.ini, `automate_card_effects` on Command_CreateGame
   (refused when the server has no cardsfolder), and `Command_ResolveCard` for a card on the
   caster's own stack. The resolver checks the whole `SubAbility$` chain before changing anything;
   a refusal sends a `RESOLVE_REFUSED` notice with the reason and leaves the game as it was.
   `ValidSelector` landed early, for `DestroyAll`'s `ValidCards$`. Tests: tests/rules and
   tests/movecard_tests/card_effects_test.cpp.)*
4. Prompt protocol (server request, player response, webatrice UI).
5. `ValidSelector` with single-target Resolve (Destroy, ChangeZone, DealDamage to players), with
   targets from arrows checked at resolve.
   *(done; no protocol change. The target is the one arrow the caster drew from the spell on the
   stack; other players' arrows and arrow colours are ignored, and zero or several arrows refuse.
   `TargetSpec` splits `ValidTgts$` into player terms (`Player`, `Opponent`, `Player.Opponent`,
   `Any`) and a `ValidSelector` for cards, and `checkSupport` allows one targeted link per chain.
   Destroy and ChangeZone (battlefield to graveyard, exile, hand, or library top or bottom) send the
   card to its owner's zone, DealDamage and targeted GainLife/LoseLife change a player's life.
   Shroud, Hexproof, Protection and Ward on the target's own script refuse. Tests:
   tests/rules and tests/movecard_tests/card_effects_test.cpp.)*
6. Additive P/T statics (`S:Mode$ Continuous` with `AddPower`/`AddToughness`) with the base,
   counters and override fields above.
7. Offered triggers, `ChangesZone` ETB first.
8. Then the frequency list from the coverage tool.

## Combat

Combat is tracked by a `CombatState` on `Server_Game` (`server_combat.h/.cpp`). It holds ids only (attacker,
controller, defender player, defender planeswalker or battle if any) and is pruned from the live board, so it
cannot drift from the table. It needs the game's automate-card-effects option, like Resolve; without it
the combat commands answer `RespFunctionNotAllowed` and nothing else about the game changes.

What slice S1 does:

- `Command_DeclareAttacker` (1310) declares one creature as an attacker, retargets it when declared again, or
  takes it out of combat (`remove`). The server checks: active player, declare attackers step (phase 5), the
  creature is on the sender's battlefield, untapped, a creature (when its types are known) and without
  `Defender` (from the card's own `K:` lines), and that the defender is a living opponent or a planeswalker or
  battle on that opponent's battlefield. A failed check sends a `COMBAT_REFUSED` notice with the reason and
  changes nothing; `force` ("Declare anyway") skips the checks about the creature, the step and the type of the
  attacked permanent. A defender that is not a real, living opponent is always refused, because the state could
  not hold it. A declared attacker gets the ordinary attacking attribute, so old clients show it.
- `Command_ConfirmCombat` (1312, attackers) locks the declaration and taps every attacker without `Vigilance`
  (remembering which ones it tapped); `unconfirm` untaps those again. Declaring or removing is refused while
  the attackers are confirmed.
- `Event_CombatChanged` (2030) carries the whole combat after every change. `Event_GameStateChanged.combat`
  (field 20) carries it on join and reconnect, so a resuming player or spectator sees the same combat.
- Pruning: a creature that leaves the battlefield or changes controller, an attacked permanent that leaves,
  a player who concedes or leaves, setting the attacking attribute off by hand, any phase change outside
  declare attackers to end of combat (5 to 8), and any turn change. Clearing at a phase change also turns the
  attacking attribute off on the declared attackers.

Manual play is never blocked. Phase changes, moves, taps, the attacking toggle, life and counter edits all work
with or without combat state; setting attacking by hand creates no combat entry.

Still manual: blockers (S2), combat damage, first strike, deathtouch, trample, lifelink, commander damage from
combat, deaths from damage, and the attack and damage triggers. Not checked at all: summoning sickness, attack
taxes, "must attack" and goad, "can't attack" statics, and keywords granted by other cards (only a card's own
face is read).

## Known gaps

- No mana, priority or combat model on the server; costs are not paid or checked.
- Damage marked on creatures is not modelled, so creature damage (Fire // Ice, Lightning Bolt at a
  creature) needs that first.
- Choices and prompts (see prompt protocol): not built yet.
- Hidden information: peeks and library searches are unsupported until reviewed.
- Undo: `Command_UndoResolve` undoes the most recent resolved spell as a single atomic unit
  (restoring the spell to the stack, reversing draws in library order, reversing life and player
  damage changes, and restoring permanents moved by `DestroyAll`, `Destroy`, or `ChangeZone` —
  including stolen permanents, counters, tokens and attachments), refusing with
  `UNDO_RESOLVE_FAILED` if any affected card has moved since resolution.
- Card types come from the card's script. A card with no script (most tokens) is a creature if it
  has P/T and otherwise unknown; a `DestroyAll` that can't tell whether such a card matches is
  refused and names the card.
- Split cards on the stack can't be resolved yet: the server doesn't know which half was cast.
- Creating a game with `automate_card_effects` on a server with no cardsfolder is refused, but
  only the resolve-side refusal has a test; the create-game check lives in the protocol handler.
- The desktop client logs resolve notices but has no Resolve button or create-game toggle yet;
  those are in webatrice only.
- Copies, face-down and layers beyond additive 7c P/T: cards touched by them stay manual.
- Command-zone `Effect` objects and `RememberObjects` state (e.g. Palace Jailer) are not modelled.
- Replacement effects (`R:`) are unsupported, and their cards stay manual.
- Owner vs controller: the player whose battlefield a card is on controls it. The owner comes from the
  "Owner:" line Cockatrice adds to the annotation when a card moves to another player's zone, so
  DestroyAll, Destroy and ChangeZone send a stolen card to its owner's zone. Other control-dependent rules
  are not modelled.
- Targets: one per spell, from one arrow drawn from the spell once it is on the stack (cards in hand
  can't be arrow sources). Multi-target, divided and "up to" spells need the prompt protocol; a
  `TargetMin$ 0` spell with no arrow is refused, so a spell cast with no target is moved by hand.
- Targeting restrictions are read only from the target's own script: keywords granted by other
  cards, and tokens without a script, are not seen. Protection and Ward always refuse.
- DealDamage resolves only at players. `ValidTgts$ Any` counts as supported in the coverage report
  although an arrow at a creature, planeswalker or battle is refused. Lifelink and Infect spells are
  refused, and so is any damage while a face-up permanent has an `R:` line for `DamageDone`; other
  prevention (emblems, command-zone effects) is not seen.
- A commander moved by Destroy or ChangeZone is not redirected to the command zone; the usual
  commander zone-change notice is raised and its owner moves it by hand.
- Tokens come from Forge's separate `tokenscripts` folder and are left out of the first slices.
- Valid-target highlighting and the stack with conditional auto-pass and priority are later work
  that builds on `ValidSelector`, the prompt protocol and Resolve.
