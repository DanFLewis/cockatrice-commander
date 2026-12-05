#include "server_rules_support.h"

#include "server_card.h"
#include "server_game.h"
#include "server_player.h"

#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>

namespace serverrules
{

QList<Server_Player *> livePlayers(Server_Game *game)
{
    QList<Server_Player *> players;
    for (Server_AbstractPlayer *p : game->getPlayers()) {
        auto *player = dynamic_cast<Server_Player *>(p);
        if (player && !player->getConceded()) {
            players.append(player);
        }
    }
    return players;
}

const rules::CardFace *faceOf(const rules::CardScriptLibrary &library, const Server_Card *card)
{
    if (card->isOfferedTrigger()) {
        return nullptr; // an offer is a prompt, not a permanent: statics and selectors never count it
    }
    if (!card->getTokenScript().isEmpty()) {
        const auto token = library.findToken(card->getTokenScript());
        return token ? &token->faces[0] : nullptr;
    }
    const auto lookup = library.find(card->getName());
    if (!lookup) {
        return nullptr;
    }
    return &lookup.script->faces[qMax(0, lookup.face)];
}

rules::CardFacts factsOf(const rules::CardScriptLibrary &library,
                         const Server_Card *card,
                         bool youControl,
                         bool isSource,
                         bool sourceAttachedTo)
{
    rules::CardFacts facts;
    facts.tapped = card->getTapped();
    facts.youControl = youControl;
    facts.isSource = isSource;
    facts.sourceAttachedTo = sourceAttachedTo;
    if (card->getFaceDown()) {
        facts.typesKnown = true; // a face-down permanent is a 2/2 creature with no other types
        facts.types = {QStringLiteral("Creature")};
    } else if (const rules::CardFace *face = faceOf(library, card)) {
        facts.typesKnown = true;
        facts.types = face->types.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        const bool creature = facts.types.contains(QStringLiteral("Creature")) ||
                              facts.types.contains(QStringLiteral("Kindred")) ||
                              facts.types.contains(QStringLiteral("Tribal"));
        for (const QString &keyword : face->keywords) {
            facts.changeling = facts.changeling || (creature && keyword.trimmed() == QLatin1String("Changeling"));
        }
    } else if (int p = 0, t = 0; !card->getPT().isEmpty() || rules::parsePT(card->getBasePT(), p, t)) {
        facts.types = {QStringLiteral("Creature")}; // a token with P/T; its other types are unknown
    }
    return facts;
}

bool basePtOf(const rules::CardScriptLibrary &library, const Server_Card *card, int &power, int &toughness)
{
    if (const rules::CardFace *face = faceOf(library, card)) {
        return face->basePowerToughness(power, toughness); // the script wins over the client's value
    }
    return rules::parsePT(card->getBasePT(), power, toughness);
}

} // namespace serverrules
