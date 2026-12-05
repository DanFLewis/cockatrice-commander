#ifndef SERVER_RULES_SUPPORT_H
#define SERVER_RULES_SUPPORT_H

#include <QList>
#include <libcockatrice/rules/valid_selector.h>

class Server_Card;
class Server_Game;
class Server_Player;

namespace rules
{
class CardScriptLibrary;
struct CardFace;
} // namespace rules

/**
 * Helpers shared by the server's card automation (server_card_effects.cpp, server_pt_statics.cpp):
 * the adapter between Server_Card and the rules library.
 */
namespace serverrules
{

/// Players still in the game: everyone who has not conceded.
QList<Server_Player *> livePlayers(Server_Game *game);

/// The card's script face, or nullptr for cards without one (most tokens).
const rules::CardFace *faceOf(const rules::CardScriptLibrary &library, const Server_Card *card);

/// What selectors need to know about @p card. @p isSource marks the card whose effect is being
/// evaluated and @p sourceAttachedTo that the source is attached to @p card.
rules::CardFacts factsOf(const rules::CardScriptLibrary &library,
                         const Server_Card *card,
                         bool youControl,
                         bool isSource = false,
                         bool sourceAttachedTo = false);

/// The card's printed P/T as integers: the script's for a card with one, otherwise the P/T the client
/// supplied when the card entered. False for a script P/T like `*` or a card with no integer base.
bool basePtOf(const rules::CardScriptLibrary &library, const Server_Card *card, int &power, int &toughness);

} // namespace serverrules

#endif
