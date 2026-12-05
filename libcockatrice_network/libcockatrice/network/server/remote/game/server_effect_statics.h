#ifndef SERVER_EFFECT_STATICS_H
#define SERVER_EFFECT_STATICS_H

#include <QList>
#include <QString>
#include <libcockatrice/rules/card_script.h>

class Server_Card;
class Server_Game;
class Server_Player;

namespace rules
{
class CardScriptLibrary;
}

/**
 * One resolved `Effect` whose static ability lasts until end of turn (FX-S1). Kept by Server_Game as ids and the
 * SVar name only: the static's text is read from the source card's script each time a compute needs it, so nothing
 * is copied. The list is cleared by the turn-ended hook, pruned when its source or controller leaves, and read
 * by the P/T, keyword and combat-restriction computes like a permanent's `S:` lines.
 */
struct EffectStatic
{
    int controllerId = -1;   ///< who the static's "You" is: the player who resolved the Effect
    int sourcePlayerId = -1; ///< whose card made it (the spell's owner, or the trigger source's controller)
    int sourceCardId = -1;   ///< that card, wherever it is now (the graveyard once a spell has resolved)
    QString svar;            ///< the SVar of the source's script that holds the static line

    bool operator==(const EffectStatic &o) const
    {
        return controllerId == o.controllerId && sourcePlayerId == o.sourcePlayerId &&
               sourceCardId == o.sourceCardId && svar == o.svar;
    }
};

namespace serverrules
{

/// An active effect static with its card and script resolved.
struct EffectStaticSource
{
    Server_Player *controller = nullptr;
    const Server_Card *card = nullptr;     ///< the card whose script holds the static (not on the battlefield)
    const rules::CardFace *face = nullptr; ///< its face
    rules::ScriptAbility ability;          ///< the static line, parsed
    QString description;                   ///< "Card name: what it does", for the game state
};

/// The card with @p cardId in any zone of the live player @p playerId, or nullptr.
Server_Card *findCardInAnyZone(Server_Game *game, int playerId, int cardId);

/// The game's effect statics whose controller and source card are still there and whose script still has the SVar.
/// Entries that can't be resolved are skipped (they are pruned by Server_Game::recomputeStatics).
QList<EffectStaticSource> effectStaticSources(Server_Game *game, const rules::CardScriptLibrary &library);

} // namespace serverrules

#endif
