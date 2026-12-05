#include "server_card_effects.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"

#include <QMap>
#include <QRegularExpression>
#include <utility>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/rules/valid_selector.h>
#include <libcockatrice/utility/zone_names.h>

namespace
{

struct Step
{
    enum Kind
    {
        Draw,
        Life,
        Destroy,
    } kind;
    QList<Server_Player *> players;
    int amount = 0;
    /// Destroy: cards keyed by (battlefield they are on, owner whose graveyard they go to)
    QMap<std::pair<Server_Player *, Server_Player *>, QList<Server_Card *>> cards;
};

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

/// The card's script face, or nullptr for cards without one (most tokens).
const rules::CardFace *faceOf(const rules::CardScriptLibrary &library, const Server_Card *card)
{
    const auto lookup = library.find(card->getName());
    if (!lookup) {
        return nullptr;
    }
    return &lookup.script->faces[qMax(0, lookup.face)];
}

rules::CardFacts factsOf(const rules::CardScriptLibrary &library, const Server_Card *card, bool youControl)
{
    rules::CardFacts facts;
    facts.tapped = card->getTapped();
    facts.youControl = youControl;
    if (card->getFaceDown()) {
        facts.typesKnown = true; // a face-down permanent is a 2/2 creature with no other types
        facts.types = {QStringLiteral("Creature")};
    } else if (const rules::CardFace *face = faceOf(library, card)) {
        facts.typesKnown = true;
        facts.types = face->types.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    } else if (!card->getPT().isEmpty()) {
        facts.types = {QStringLiteral("Creature")}; // a token with P/T; its other types are unknown
    }
    return facts;
}

/// The card's owner. A card that moved to another player's zone carries an "Owner: name" line in its
/// annotation (see Server_AbstractPlayer::onCardBeingMoved); otherwise the battlefield's player owns it.
/// Returns nullptr when the annotation names nobody in the game.
Server_Player *ownerOf(Server_Game *game, const Server_Card *card, Server_Player *battlefield)
{
    static const QRegularExpression ownerRegex{QStringLiteral("Owner: ?([^\n]+)")};
    const QRegularExpressionMatch match = ownerRegex.match(card->getAnnotation());
    if (!match.hasMatch()) {
        return battlefield;
    }
    const QString name = match.captured(1).trimmed();
    for (Server_AbstractPlayer *p : game->getPlayers()) {
        auto *player = qobject_cast<Server_Player *>(p);
        if (player && player->getUserInfo() &&
            QString::compare(QString::fromStdString(player->getUserInfo()->name()), name, Qt::CaseInsensitive) == 0) {
            return player;
        }
    }
    return nullptr;
}

void moveCards(GameEventStorage &ges,
               Server_Player *mover,
               Server_CardZone *from,
               const QList<Server_Card *> &cards,
               Server_CardZone *to)
{
    QList<CardToMove *> moves;
    for (const Server_Card *card : cards) {
        auto *move = new CardToMove;
        move->set_card_id(card->getId());
        moves.append(move);
    }
    mover->moveCard(ges, from, QList<const CardToMove *>(moves.cbegin(), moves.cend()), to, 0, 0);
    qDeleteAll(moves);
}

bool isIndestructible(const rules::CardScriptLibrary &library, const Server_Card *card)
{
    const rules::CardFace *face = card->getFaceDown() ? nullptr : faceOf(library, card);
    return face && face->keywords.contains(QStringLiteral("Indestructible"));
}

} // namespace

CardEffectResolver::CardEffectResolver(Server_Game *_game,
                                       Server_Player *_caster,
                                       const rules::CardScriptLibrary &_library)
    : game(_game), caster(_caster), library(_library)
{
}

QString CardEffectResolver::resolve(Server_Card *card, Server_CardZone *stack, GameEventStorage &ges)
{
    if (card->getFaceDown()) {
        return QStringLiteral("face-down spells are resolved by hand");
    }
    const auto lookup = library.find(card->getName());
    if (!lookup) {
        return QStringLiteral("no card script for this card");
    }
    if (lookup.face < 0) {
        return QStringLiteral("split card: resolve the half you cast by hand");
    }
    const rules::CardFace &face = lookup.script->faces[lookup.face];
    const rules::FaceSupport support = rules::checkSupport(face);
    if (support.vetoed) {
        return QStringLiteral("this card has effects the server does not automate (%1)")
            .arg(support.vetoReasons.join(QStringLiteral(", ")));
    }

    int spell = -1;
    for (int i = 0; i < face.abilities.size(); ++i) {
        if (face.abilities[i].kind == QLatin1String("SP")) {
            if (spell != -1) {
                return QStringLiteral("this spell has several modes; resolve it by hand");
            }
            spell = i;
        }
    }
    if (spell == -1) {
        return QStringLiteral("not a spell with an effect to resolve");
    }
    const QString source = QStringLiteral("A:%1").arg(spell);
    for (const rules::AbilitySupport &a : support.abilities) {
        if (a.source == source && !a.supported) {
            return QStringLiteral("not automated yet (%1)").arg(a.reasons.join(QStringLiteral(", ")));
        }
    }

    // Plan every step before changing anything.
    const QList<Server_Player *> players = livePlayers(game);
    auto definedPlayers = [&](const QString &defined) {
        QList<Server_Player *> result;
        for (Server_Player *p : players) {
            const bool you = p == caster;
            if (defined == QLatin1String("Player") || (defined == QLatin1String("You") && you) ||
                (defined != QLatin1String("You") && defined != QLatin1String("Player") && !you)) {
                result.append(p);
            }
        }
        return result;
    };

    QList<Step> steps;
    rules::ScriptAbility link = face.abilities[spell];
    for (int depth = 0; link.isValid() && depth <= 16; ++depth) {
        if (link.has(QStringLiteral("ValidTgts"))) {
            return QStringLiteral("spells with targets are not automated yet");
        }
        const QString api = link.api;
        const QString defined = link.param(QStringLiteral("Defined"), QStringLiteral("You")).trimmed();
        if (api == QLatin1String("Draw")) {
            steps.append({Step::Draw, definedPlayers(defined), link.param(QStringLiteral("NumCards"), "1").toInt()});
        } else if (api == QLatin1String("GainLife") || api == QLatin1String("LoseLife")) {
            const int amount = link.param(QStringLiteral("LifeAmount"), "1").toInt();
            for (const Server_Player *p : definedPlayers(defined)) {
                if (!p->hasLifeCounter()) {
                    return QStringLiteral("%1 has no life counter").arg(QString::fromStdString(p->getUserInfo()->name()));
                }
            }
            steps.append({Step::Life, definedPlayers(defined), api == QLatin1String("GainLife") ? amount : -amount});
        } else if (api == QLatin1String("DestroyAll")) {
            const QString valid = link.param(QStringLiteral("ValidCards"));
            const rules::ValidSelector selector = rules::ValidSelector::parse(valid);
            Step step{Step::Destroy, {}, 0};
            for (Server_Player *p : players) {
                Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
                for (Server_Card *permanent : table ? table->getCards() : QList<Server_Card *>()) {
                    const rules::Match m = selector.matches(factsOf(library, permanent, p == caster));
                    if (m == rules::Match::Unknown) {
                        return QStringLiteral("can't tell whether %1 is %2; resolve it by hand")
                            .arg(permanent->getName(), valid);
                    }
                    if (m == rules::Match::Yes && !isIndestructible(library, permanent)) {
                        Server_Player *owner = ownerOf(game, permanent, p);
                        if (!owner) {
                            return QStringLiteral("can't find the owner of %1 named in its annotation")
                                .arg(permanent->getName());
                        }
                        if (owner->getConceded()) {
                            return QStringLiteral("the owner of %1 has left the game; remove it by hand")
                                .arg(permanent->getName());
                        }
                        // The way back to the owner's battlefield refuses cards that are attached or have
                        // attachments, which would leave the card behind and stop the rest of the move.
                        if (owner != p && (permanent->getParentCard() || !permanent->getAttachedCards().isEmpty())) {
                            return QStringLiteral("%1 is attached or has attachments; resolve it by hand")
                                .arg(permanent->getName());
                        }
                        step.cards[{p, owner}].append(permanent);
                    }
                }
            }
            steps.append(step);
        } else if (api != QLatin1String("Cleanup")) {
            return QStringLiteral("%1 is not resolved by the server yet").arg(api);
        }
        const QString sub = link.param(QStringLiteral("SubAbility"));
        if (sub.isEmpty()) {
            break;
        }
        link = rules::ScriptAbility::parse(face.svars.value(sub));
    }

    for (const Step &step : steps) {
        switch (step.kind) {
            case Step::Draw:
                for (Server_Player *p : step.players) {
                    p->drawCards(ges, step.amount);
                }
                break;
            case Step::Life:
                for (Server_Player *p : step.players) {
                    p->changeLife(step.amount, ges);
                }
                break;
            case Step::Destroy:
                for (auto it = step.cards.cbegin(); it != step.cards.cend(); ++it) {
                    Server_Player *battlefield = it.key().first;
                    Server_Player *owner = it.key().second;
                    // A card can only move to another player's battlefield, so a card controlled by someone
                    // else first goes back to its owner's battlefield (as on concede), then to the graveyard.
                    // Moving to another player gives the card a new id, so ids are read at each move.
                    if (battlefield != owner) {
                        moveCards(ges, battlefield, battlefield->getZones().value(ZoneNames::TABLE), it.value(),
                                  owner->getZones().value(ZoneNames::TABLE));
                    }
                    moveCards(ges, owner, owner->getZones().value(ZoneNames::TABLE), it.value(),
                              owner->getZones().value(ZoneNames::GRAVE));
                }
                break;
        }
    }

    CardToMove spellMove;
    spellMove.set_card_id(card->getId());
    caster->moveCard(ges, stack, {&spellMove}, caster->getZones().value(ZoneNames::GRAVE), 0, 0);
    return {};
}
