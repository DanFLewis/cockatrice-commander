#ifndef COCKATRICE_SERVER_KEYWORD_STATICS_H
#define COCKATRICE_SERVER_KEYWORD_STATICS_H

#include <QStringList>

class Server_Card;
class Server_Game;

namespace rules
{
class CardScriptLibrary;
}

/// The keywords the battlefield's `S:Mode$ Continuous | AddKeyword$` statics grant a card right now.
struct GrantedKeywords
{
    QStringList keywords; ///< each keyword once, in the order found
    bool unknown = false; ///< a grant or selector could not be evaluated; the list may be incomplete
};

/**
 * Works out the keywords granted to @p card from the live board. Nothing is cached: every call walks every
 * live player's face-up permanents. A grant the server can't evaluate, or a selector that can't be decided,
 * adds nothing and sets `unknown`. Face-down permanents neither grant nor receive.
 */
GrantedKeywords grantedKeywordsOf(Server_Game *game, const rules::CardScriptLibrary &library, const Server_Card *card);

#endif
