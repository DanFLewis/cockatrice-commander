#include "server_rules_support.h"

#include "server_card.h"
#include "server_game.h"
#include "server_player.h"

#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/cost.h>
#include <QHash>
#include <QSet>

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

FaceChoice chooseFace(const rules::CardScriptLibrary &library, const Server_Card *card, const QString &faceName)
{
    const auto lookup = library.find(card->getName());
    if (!lookup) {
        return {};
    }
    // The names are client-supplied: only one that is a face of this very script counts.
    for (const QString &name : {faceName, card->getActiveFace()}) {
        if (!name.isEmpty()) {
            if (const int index = lookup.script->faceIndex(name); index >= 0) {
                return {lookup.script, index};
            }
        }
    }
    return {lookup.script, lookup.face};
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
    const FaceChoice choice = chooseFace(library, card);
    return choice ? &choice.script->faces[choice.face] : nullptr;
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
    facts.attacking = card->getAttacking();
    facts.commanderKnown = true;
    facts.isCommander = card->isCommander();
    if (int p = 0, t = 0; rules::parsePT(card->getPT(), p, t)) {
        facts.powerKnown = true;
        facts.power = p;
        facts.toughness = t;
    }
    if (!card->getTokenScript().isEmpty()) {
        facts.tokenKnown = true;
        facts.isToken = true;
        facts.cmcKnown = true; // a token has no mana cost
    }
    if (card->getFaceDown()) {
        facts.typesKnown = true; // a face-down permanent is a 2/2 creature with no other types
        facts.types = {QStringLiteral("Creature")};
        facts.cmcKnown = true; // a face-down permanent has mana value 0
    } else if (const rules::CardFace *face = faceOf(library, card)) {
        facts.typesKnown = true;
        facts.cmcKnown = true;
        facts.cmc = rules::ManaCost::parse(face->manaCost).manaValue();
        facts.keywordsKnown = true;
        facts.keywords = face->keywords;
        if (card->getTokenScript().isEmpty()) {
            facts.tokenKnown = true; // a scripted card that isn't from a token script is a real card
        }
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

namespace
{

QString colorName(QChar letter)
{
    switch (letter.toLatin1()) {
        case 'W': return QStringLiteral("White");
        case 'U': return QStringLiteral("Blue");
        case 'B': return QStringLiteral("Black");
        case 'R': return QStringLiteral("Red");
        case 'G': return QStringLiteral("Green");
        default: return QString(); // C is colourless, not a colour
    }
}

} // namespace

rules::SpellFacts spellFactsOf(const rules::CardScriptLibrary &library, const Server_Card *card, bool youControl)
{
    rules::SpellFacts spell;
    spell.card = factsOf(library, card, youControl);
    const rules::CardFace *face = card->getFaceDown() ? nullptr : faceOf(library, card);
    if (!face) {
        return spell;
    }
    spell.colorsKnown = true;
    static const QString order = QStringLiteral("WUBRG");
    QSet<QString> found;
    if (!face->colors.trimmed().isEmpty()) {
        static const QHash<QString, QString> words = {{"white", "White"}, {"blue", "Blue"}, {"black", "Black"},
                                                      {"red", "Red"},     {"green", "Green"}};
        for (const QString &word : face->colors.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            if (const QString name = words.value(word.trimmed().toLower()); !name.isEmpty()) {
                found.insert(name);
            }
        }
    } else {
        const rules::ManaCost cost = rules::ManaCost::parse(face->manaCost);
        if (!cost.valid) {
            spell.colorsKnown = false;
            return spell;
        }
        for (const rules::ManaShard &shard : cost.shards) {
            for (const QChar letter : shard.colors) {
                if (shard.kind != rules::ManaShard::Colorless && !colorName(letter).isEmpty()) {
                    found.insert(colorName(letter));
                }
            }
        }
    }
    for (const QChar letter : order) {
        if (found.contains(colorName(letter))) {
            spell.colors.append(colorName(letter));
        }
    }
    return spell;
}

bool basePtOf(const rules::CardScriptLibrary &library, const Server_Card *card, int &power, int &toughness)
{
    if (const rules::CardFace *face = faceOf(library, card)) {
        return face->basePowerToughness(power, toughness); // the script wins over the client's value
    }
    return rules::parsePT(card->getBasePT(), power, toughness);
}

} // namespace serverrules
