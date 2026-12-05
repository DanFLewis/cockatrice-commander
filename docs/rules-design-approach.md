# Rules automation: design approach

This file records the principles behind the Commander rules automation in Servatrice and webatrice, so
that each new slice is designed the same way. [forge-rules.md](forge-rules.md) covers how the Forge
script interpreter works, along with each subsystem's decisions. [proto-registry.md](proto-registry.md)
lists the reserved protocol numbers. When a slice raises a question this file doesn't answer, settle it
with the person who owns the project and add the answer here.

## Scope

- Commander comes first, and Commander games here always have three or more players. Nothing needs to
  handle two-player Commander. Other formats get rules support only when it falls out of the Commander work.
- Automation is opt-in per game ("Automate card effects"), independent of the Commander rules flag. A
  game with it off behaves like stock Cockatrice.

## Principles

### 1. Manual play always works

Automation assists the players. It never takes an action away from them. Every action a player can take
by hand in stock Cockatrice still works with automation on: moving cards, setting P/T, adding counters,
drawing arrows, tapping. If an automated feature and a manual action disagree, the manual action wins and
the automation adapts (see principle 3).

### 2. Advise, don't block

When the server can check a rule, it reports a problem as an *issue* or a notice and lets the player
proceed anyway. Where a command can be refused (declaring an attacker that can't attack, blocking without
enough blockers for menace), it carries a `force` flag that the client shows as "Declare anyway". A
refusal without a `force` path is kept for cases where the server can't compute a correct result at all,
such as an unparsable P/T or an unsupported replacement effect. Then the step stays manual.

Some state is tracked and never enforced: the global stack order, priority, and state-based actions,
which are reported as advisory notices. No command is refused because of them.

### 3. No shadow state

The server derives rules state from the live board after every command. It does not keep a separate
model of the game that manual actions could put out of sync. Static P/T bonuses, granted keywords and
similar values are recomputed each time. Values a player set by hand (a P/T override) are sticky until
the player clears them, and recomputes leave them alone.

### 4. When unsure, leave it manual

A wrong number is worse than no number. If the interpreter does not fully understand an ability, or a
card is affected by something outside what's supported (copy effects, face-down cards, layers beyond
additive P/T, selectors that need hidden information), that card or ability stays manual and the
players handle it. Coverage is judged per ability chain: an ability is automated only when every step of
its chain is supported. docs/forge-coverage.md tracks the counts and the reasons cards stay manual.

### 5. Every automated action can be undone as a unit

Each resolve, combat damage step, mana payment or trigger batch emits ordinary game events and records
enough to undo itself as one step. An undo is refused when the board has moved on in a way that makes
it unsafe, for example when a milled card has already left the graveyard. New effect handlers supply
`plan`, `execute` and `undo` together.

### 6. Effects run on explicit commands

Effects run when a player asks for them: resolve, confirm combat, deal damage, tap for mana. Moving a
card by hand does not run its effect. The one exception is enter-the-battlefield replacements such as
"enters tapped", which apply to manual moves too, because skipping them would leave the board wrong.

### 7. Hidden information stays hidden

Anything that reads a hidden zone (library searches, peeking, `Dig`) waits until it can go through the
existing private-reveal paths. The server never sends a player information they could not see at a
physical table.

### 8. Bounded output

Automation must not flood a game. Trigger offers are capped at about 25 per command and 50 pending per
player, both configurable. Triggers past the cap are dropped and a notice tells players to resolve them
by hand. New features that can fan out (mass effects, repeat-each, copies) need a similar cap.

### 9. Forge scripts are read at runtime

The interpreter reads Forge card scripts and token scripts from an operator-configured checkout. They are
GPL-3 and are never copied into this repository. Test fixtures are made-up cards written in Forge's
syntax.

## Client (webatrice) choices

- Highlight legal targets only while a player is aiming and while they hover a spell on the shared
  stack. Nothing lights up just because a spell is on the stack.
- Server issues are shown next to the action they're about, with the `force` option where the server
  offers one. They aren't modal errors.
- Rules controls (prompts, combat, priority, undo) sit in docked bars and do not cover the battlefield.
- Automated arrows and state (combat, damage, offered triggers) come from the server snapshot, so a
  reconnect restores them. The client doesn't build its own copy.
- The desktop client ignores prompts, so a prompt always has a timeout and a manual fallback.

## Slices and PRs

- Each step is one PR, cut from `commander-rules` (server) or `main` (webatrice). No stacked branches.
- A new rules family usually lands as a parser slice first (a spec type, its own test file, no server
  changes), then a server slice that uses it, then a webatrice slice for the UI.
- Reserve protocol numbers in [proto-registry.md](proto-registry.md) before using them.
  `proto_numbers_test` fails on collisions.
- Each slice runs the tests for what it adds or changes. Breakage elsewhere is fixed on the base branch
  after merges.

## Checklist for a new slice

1. What does a player do by hand today, and does that still work unchanged?
2. Which rule checks are advisory, and which refusals have a `force` path?
3. Where does the state come from? It should be recomputed from the board, not cached alongside it.
4. Which cards or cases stay manual, and does forge-coverage report the reason?
5. How is it undone, and when is undo refused?
6. Can it reveal hidden information or produce unbounded output?
7. Which protocol numbers does it need, and are they reserved?
