#ifndef SERVER_PT_STATICS_H
#define SERVER_PT_STATICS_H

class GameEventStorage;
class Server_Game;

namespace rules
{
class CardScriptLibrary;
}

/**
 * Computes power and toughness from additive `S:Mode$ Continuous` statics (docs/forge-rules.md, build
 * order step 6): a creature's base plus the bonuses of every static on the battlefield that affects it.
 * Changed values are sent as ordinary Event_SetCardAttr events on @p ges, so clients see the same events
 * as for a manual edit.
 *
 * A card stays manual, with its P/T untouched, when a player has edited its P/T, it is face down, it has
 * no integer base, or a static the server can't evaluate might affect it.
 */
void recomputePtStatics(Server_Game *game, const rules::CardScriptLibrary &library, GameEventStorage &ges);

#endif
