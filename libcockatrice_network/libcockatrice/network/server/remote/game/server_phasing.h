#ifndef SERVER_PHASING_H
#define SERVER_PHASING_H

#include <QList>
#include <QSet>

class GameEventStorage;
class Server_Card;
class Server_Game;
class Server_Player;

/**
 * PHASING. A phased-out permanent stays on the battlefield with everything it has but is treated as though it does not
 * exist (serverrules::exists). Auras, Equipment and Fortifications attached to it phase out with it ("indirectly") and
 * phase in with it. Each function sets the flags and sends one attribute event per card that changed.
 */
namespace phasing
{

/// Phases @p card out, and every card attached to it (recursively) unless that card is in @p direct (those are phased
/// out on their own). Returns the cards whose flag changed, @p card first. Empty when @p card was already phased out.
QList<Server_Card *> phaseOut(GameEventStorage &ges, Server_Card *card, const QSet<Server_Card *> &direct = {});

/// Phases @p card in with the cards that phased out indirectly with it. Returns the cards that changed.
QList<Server_Card *> phaseIn(GameEventStorage &ges, Server_Card *card);

/// Sets or clears the flag of @p card by hand (Command_SetCardAttr): the same attached-cards rule, nothing else.
/// Clearing an indirectly phased-out card by hand is allowed (manual play always works).
QList<Server_Card *> setByHand(GameEventStorage &ges, Server_Card *card, bool out);

/// The permanents on @p player's battlefield phase in (the start of their turn, before they untap). Cards that phased
/// out indirectly phase in with their host; one whose host is gone or is not phased out phases in on its own. Sends a
/// PHASED_IN notice. Returns how many permanents changed.
int phaseInForPlayer(Server_Game *game, Server_Player *player, GameEventStorage &ges);

} // namespace phasing

#endif
