#ifndef SERVER_ABILITIES_H
#define SERVER_ABILITIES_H

#include <QString>
#include <libcockatrice/rules/cost.h>

class GameEventStorage;
class Server_Card;
class Server_Player;
namespace rules
{
struct CardFace;
class CardScriptLibrary;
}

/// Whether the server will run ability @p abilityIndex of @p face. @c reason is empty when it will.
struct AbilityRefusal
{
    QString reason;
    /// "the server does not automate this" rather than "there is nothing to activate".
    bool unsupported = false;
    /// The index is a mana ability (they stay on TapForMana).
    bool mana = false;
};

/// The one place that decides what Command_ActivateAbility accepts, shared with the ability list of
/// Response_CardSupport so both always agree on indices.
AbilityRefusal checkAbility(const rules::CardFace &face, int abilityIndex);

/// What Command_ActivateAbility did (plan-stack-effects-and-abilities.md B).
struct AbilityActivation
{
    /// The ability token now on the activator's stack; null when refused.
    Server_Card *token = nullptr;
    /// Why the server will not run it; set exactly when @c token is null.
    QString reason;
    /// The refusal is "the server does not automate this" rather than "there is nothing to activate".
    bool unsupported = false;
    /// A rule the activation may break (sorcery speed); never a refusal.
    QString advisory;
    /// The source card's name, empty for a face-down card.
    QString cardName;
};

/// Puts an ability token for ability @p abilityIndex (an index into the face's `A:` lines) of @p source on
/// @p player's stack. Refuses only what cannot run: a face-down or script-less card, an index that is not an
/// activated ability, a mana ability (those stay on TapForMana) or a chain the server does not automate.
/// Costs are never checked here; the token's own Cost$ is offered through Command_PayCost.
AbilityActivation activateAbility(Server_Player *player,
                                  const rules::CardScriptLibrary &library,
                                  Server_Card *source,
                                  int abilityIndex,
                                  GameEventStorage &ges);

/// What Command_ActivateAbility with `cycle` found on a card in hand.
struct CyclingCheck
{
    /// Why the server will not cycle it; empty when it will.
    QString reason;
    /// The refusal is "the server does not automate this" rather than "there is nothing to cycle".
    bool unsupported = false;
    /// The plain `Cycling` cost (valid when @c reason is empty).
    rules::Cost cost;
};

/// Looks for a plain `Cycling` keyword on @p card (in hand) that the server can pay. TypeCycling stays manual
/// (it needs a library search the cycle path does not run); several Cycling lines use the first readable one.
CyclingCheck checkCycling(const rules::CardScriptLibrary &library, Server_Card *card);

#endif
