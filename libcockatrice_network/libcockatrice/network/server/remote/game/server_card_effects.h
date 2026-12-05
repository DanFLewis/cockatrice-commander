#ifndef SERVER_CARD_EFFECTS_H
#define SERVER_CARD_EFFECTS_H

#include <QString>

class GameEventStorage;
class Server_Card;
class Server_CardZone;
class Server_Game;
class Server_Player;

namespace rules
{
class CardScriptLibrary;
}

/**
 * Runs a spell's Forge script on the server (docs/forge-rules.md, build order steps 3 and 5).
 *
 * Supported today: spells with exactly one spell ability whose chain uses only Draw, GainLife,
 * LoseLife, DestroyAll, Destroy, ChangeZone (battlefield to graveyard, exile, hand or library),
 * DealDamage to a player and Cleanup, with no choices. At most one link may have a target, which
 * comes from the one arrow the caster drew from the spell. Everything is checked before anything
 * changes, so a refused resolve leaves the game as it was. Effects run through the ordinary
 * primitives (draw, set counter, move card), so clients see normal events.
 */
class CardEffectResolver
{
public:
    CardEffectResolver(Server_Game *game, Server_Player *caster, const rules::CardScriptLibrary &library);

    /// Resolves @p card, which is on the caster's stack. Returns an empty string on success, or
    /// the reason nothing happened.
    QString resolve(Server_Card *card, Server_CardZone *stack, GameEventStorage &ges);

private:
    Server_Game *game;
    Server_Player *caster;
    const rules::CardScriptLibrary &library;
};

#endif
