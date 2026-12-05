#ifndef SERVER_ABILITIES_H
#define SERVER_ABILITIES_H

#include <QString>

class GameEventStorage;
class Server_Card;
class Server_Player;
namespace rules
{
class CardScriptLibrary;
}

/// What Command_ActivateAbility did (plan-stack-effects-and-abilities.md B).
struct AbilityActivation
{
    /// The ability token now on the activator's stack; null when refused.
    Server_Card *token = nullptr;
    /// Why the server will not run it; set exactly when @c token is null.
    QString reason;
    /// The refusal is "the server does not automate this" rather than "there is nothing to activate".
    bool unsupported = false;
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

#endif
