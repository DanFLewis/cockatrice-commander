#ifndef COCKATRICE_SERVER_TOP_CARD_STATICS_H
#define COCKATRICE_SERVER_TOP_CARD_STATICS_H

class Server_Game;
class GameEventStorage;

namespace serverrules
{

/**
 * MAYLOOKAT-TOPLIB: derives each library's static top-card properties from the MayLookAt statics in play
 * (rules::LookTopStatic) and tells the table when the effective "always reveal / always look at top card" changes.
 *
 * Nothing is stored beyond the derived flags on Server_CardZone, which are recomputed from the board after every
 * command, so an undo, a zone change or a reconnect needs nothing of its own. The player's own setting is kept apart
 * and still works; the effective value is either. With automation off every derived flag is false.
 *
 * @p resend: re-announce the effective value of every library a static holds (after a manual zone-properties
 * command, whose own event carries only the player's setting).
 */
void applyTopCardStatics(Server_Game *game, GameEventStorage &ges, bool resend = false);

} // namespace serverrules

#endif
