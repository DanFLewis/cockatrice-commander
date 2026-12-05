#include "server_card_effects.h"

#include "server_arrow.h"
#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"

#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <utility>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/rules/target_spec.h>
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
        LeaveBattlefield,
    } kind;
    QList<Server_Player *> players;
    int amount = 0;
    /// LeaveBattlefield: cards keyed by (battlefield they are on, owner whose zone they go to)
    QMap<std::pair<Server_Player *, Server_Player *>, QList<Server_Card *>> cards;
    /// LeaveBattlefield: the owner's zone the cards go to, and where in it (-1 is the bottom)
    QString destination = ZoneNames::GRAVE;
    int x = 0;
};

/// The one target an arrow from the spell points at.
struct Target
{
    Server_Player *player = nullptr;
    Server_Card *card = nullptr;
    Server_Player *controller = nullptr; ///< whose battlefield the card is on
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

/// A card's name for a notice everyone sees; a face-down card's name is hidden.
QString nameOf(const Server_Card *card)
{
    return card->getFaceDown() ? QStringLiteral("a face-down card") : card->getName();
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

/// Finds the owner of @p permanent on @p battlefield and checks that it can go to one of the owner's
/// zones. Returns the reason it can't, or an empty string.
QString findOwner(Server_Game *game, const Server_Card *permanent, Server_Player *battlefield, Server_Player *&owner)
{
    owner = ownerOf(game, permanent, battlefield);
    if (!owner) {
        return QStringLiteral("can't find the owner of %1 named in its annotation").arg(nameOf(permanent));
    }
    if (owner->getConceded()) {
        return QStringLiteral("the owner of %1 has left the game; remove it by hand").arg(nameOf(permanent));
    }
    // The way back to the owner's battlefield refuses cards that are attached or have attachments, which
    // would leave the card behind and stop the rest of the move.
    if (owner != battlefield && (permanent->getParentCard() || !permanent->getAttachedCards().isEmpty())) {
        return QStringLiteral("%1 is attached or has attachments; resolve it by hand").arg(nameOf(permanent));
    }
    return {};
}

void moveCards(GameEventStorage &ges,
               Server_Player *mover,
               Server_CardZone *from,
               const QList<Server_Card *> &cards,
               Server_CardZone *to,
               int x)
{
    QList<CardToMove *> moves;
    for (const Server_Card *card : cards) {
        auto *move = new CardToMove;
        move->set_card_id(card->getId());
        moves.append(move);
    }
    mover->moveCard(ges, from, QList<const CardToMove *>(moves.cbegin(), moves.cend()), to, x, 0);
    qDeleteAll(moves);
}

bool isIndestructible(const rules::CardScriptLibrary &library, const Server_Card *card)
{
    const rules::CardFace *face = card->getFaceDown() ? nullptr : faceOf(library, card);
    return face && face->keywords.contains(QStringLiteral("Indestructible"));
}

/// The zone a ChangeZone Destination$ names, or an empty string for zones not resolved yet.
QString zoneFor(const QString &destination)
{
    if (destination == QLatin1String("Graveyard")) {
        return ZoneNames::GRAVE;
    }
    if (destination == QLatin1String("Exile")) {
        return ZoneNames::EXILE;
    }
    if (destination == QLatin1String("Hand")) {
        return ZoneNames::HAND;
    }
    if (destination == QLatin1String("Library")) {
        return ZoneNames::DECK;
    }
    return {};
}

/// Reads the target of @p link from the caster's arrows that start at @p spell. Arrows give one
/// target with no slots or amounts, so exactly one arrow is needed. Returns the reason there is no
/// legal target, or an empty string.
QString findTarget(const rules::CardScriptLibrary &library,
                   Server_Player *caster,
                   const Server_Card *spell,
                   const rules::ScriptAbility &link,
                   Target &target)
{
    const QString valid = link.param(QStringLiteral("ValidTgts")).trimmed();
    const rules::TargetSpec spec = rules::TargetSpec::parse(valid);
    QList<Server_Arrow *> arrows;
    for (Server_Arrow *arrow : caster->getArrows()) {
        if (arrow->getStartCard() == spell) {
            arrows.append(arrow);
        }
    }
    if (arrows.isEmpty()) {
        QString reason = QStringLiteral("draw an arrow from this spell on the stack to its target, then resolve");
        if (link.param(QStringLiteral("TargetMin")).trimmed() == QLatin1String("0")) {
            reason += QStringLiteral(" (or put it in the graveyard by hand if it has no target)");
        }
        return reason;
    }
    if (arrows.size() > 1) {
        return QStringLiteral("this spell has one target; remove the extra arrows");
    }

    Server_ArrowTarget *item = arrows.first()->getTargetItem();
    if (auto *player = dynamic_cast<Server_Player *>(item)) {
        if (spec.players == rules::TargetSpec::None) {
            return QStringLiteral("this spell can't target a player (%1)").arg(valid);
        }
        if (player->getConceded()) {
            return QStringLiteral("the targeted player has left the game");
        }
        if (spec.players == rules::TargetSpec::OpponentsOnly && player == caster) {
            return QStringLiteral("this spell targets an opponent, not you");
        }
        target.player = player;
        return {};
    }
    auto *card = dynamic_cast<Server_Card *>(item);
    if (!card) {
        return QStringLiteral("can't tell what the arrow points at; resolve it by hand");
    }
    if (!spec.hasCards) {
        return QStringLiteral("this spell can't target a card (%1)").arg(valid);
    }
    Server_CardZone *zone = card->getZone();
    if (!zone || zone->getName() != QLatin1String(ZoneNames::TABLE)) {
        return QStringLiteral("%1 is not on the battlefield").arg(nameOf(card));
    }
    auto *controller = dynamic_cast<Server_Player *>(zone->getPlayer());
    if (!controller || controller->getConceded()) {
        return QStringLiteral("the controller of %1 has left the game; resolve it by hand").arg(nameOf(card));
    }
    const rules::Match m = spec.cards.matches(factsOf(library, card, controller == caster));
    if (m == rules::Match::No) {
        return QStringLiteral("%1 is not a legal target (%2)").arg(nameOf(card), valid);
    }
    if (m == rules::Match::Unknown) {
        return QStringLiteral("can't tell whether %1 is %2; resolve it by hand").arg(nameOf(card), valid);
    }
    // Keywords that stop targeting are only read from the card's own script; granted ones are not seen.
    const rules::CardFace *face = card->getFaceDown() ? nullptr : faceOf(library, card);
    for (const QString &keyword : face ? face->keywords : QStringList()) {
        const QString name = keyword.section(QLatin1Char(':'), 0, 0).trimmed();
        if (name == QLatin1String("Shroud") || (name.startsWith(QLatin1String("Hexproof")) && controller != caster)) {
            return QStringLiteral("%1 has %2 and can't be targeted").arg(nameOf(card), name);
        }
        if (name.startsWith(QLatin1String("Protection")) || name.startsWith(QLatin1String("Ward"))) {
            return QStringLiteral("%1 has %2; resolve it by hand").arg(nameOf(card), name);
        }
    }
    target.card = card;
    target.controller = controller;
    return {};
}

/// A face-up permanent with a replacement effect for damage, which the server can't apply.
const Server_Card *damageReplacer(const rules::CardScriptLibrary &library, const QList<Server_Player *> &players)
{
    for (Server_Player *p : players) {
        Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
        for (const Server_Card *permanent : table ? table->getCards() : QList<Server_Card *>()) {
            const rules::CardFace *face = permanent->getFaceDown() ? nullptr : faceOf(library, permanent);
            for (const rules::ScriptAbility &r : face ? face->replacements : QList<rules::ScriptAbility>()) {
                if (r.api == QLatin1String("DamageDone")) {
                    return permanent;
                }
            }
        }
    }
    return nullptr;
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

    QList<rules::ScriptAbility> chain;
    for (rules::ScriptAbility link = face.abilities[spell]; link.isValid() && chain.size() <= 16;) {
        chain.append(link);
        const QString sub = link.param(QStringLiteral("SubAbility"));
        if (sub.isEmpty()) {
            break;
        }
        link = rules::ScriptAbility::parse(face.svars.value(sub));
    }

    // Targets come from the caster's arrows, and only for one link (checkSupport refuses more).
    // Arrows are deleted as soon as their cards move, so the target is read once, here.
    Target target;
    for (const rules::ScriptAbility &link : chain) {
        if (link.has(QStringLiteral("ValidTgts"))) {
            const QString reason = findTarget(library, caster, card, link, target);
            if (!reason.isEmpty()) {
                return reason;
            }
            break;
        }
    }

    QList<Step> steps;
    QSet<const Server_Card *> leaving; // a card can only leave the battlefield once
    auto leave = [&](Server_Card *permanent, Server_Player *battlefield, Step &step) {
        if (leaving.contains(permanent)) {
            return QStringLiteral("%1 would leave the battlefield twice; resolve it by hand").arg(nameOf(permanent));
        }
        Server_Player *owner = nullptr;
        const QString reason = findOwner(game, permanent, battlefield, owner);
        if (reason.isEmpty()) {
            leaving.insert(permanent);
            step.cards[{battlefield, owner}].append(permanent);
        }
        return reason;
    };
    int targetedLinks = 0;
    for (const rules::ScriptAbility &link : chain) {
        const QString api = link.api;
        const QString defined = link.param(QStringLiteral("Defined"), QStringLiteral("You")).trimmed();
        const bool targeted = link.has(QStringLiteral("ValidTgts"));
        if (targeted && ++targetedLinks > 1) {
            return QStringLiteral("only one effect of a spell can have a target; resolve it by hand");
        }
        if (api == QLatin1String("Draw") && !targeted) {
            steps.append({Step::Draw, definedPlayers(defined), link.param(QStringLiteral("NumCards"), "1").toInt()});
        } else if (api == QLatin1String("GainLife") || api == QLatin1String("LoseLife")) {
            if (targeted && !target.player) {
                return QStringLiteral("this spell targets a player, not a card");
            }
            const QList<Server_Player *> affected = targeted ? QList<Server_Player *>{target.player}
                                                             : definedPlayers(defined);
            const int amount = link.param(QStringLiteral("LifeAmount"), "1").toInt();
            for (const Server_Player *p : affected) {
                if (!p->hasLifeCounter()) {
                    return QStringLiteral("%1 has no life counter").arg(QString::fromStdString(p->getUserInfo()->name()));
                }
            }
            steps.append({Step::Life, affected, api == QLatin1String("GainLife") ? amount : -amount});
        } else if (api == QLatin1String("DestroyAll") && !targeted) {
            const QString valid = link.param(QStringLiteral("ValidCards"));
            const rules::ValidSelector selector = rules::ValidSelector::parse(valid);
            Step step{Step::LeaveBattlefield, {}, 0};
            for (Server_Player *p : players) {
                Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
                for (Server_Card *permanent : table ? table->getCards() : QList<Server_Card *>()) {
                    const rules::Match m = selector.matches(factsOf(library, permanent, p == caster));
                    if (m == rules::Match::Unknown) {
                        return QStringLiteral("can't tell whether %1 is %2; resolve it by hand")
                            .arg(nameOf(permanent), valid);
                    }
                    if (m == rules::Match::Yes && !isIndestructible(library, permanent)) {
                        const QString reason = leave(permanent, p, step);
                        if (!reason.isEmpty()) {
                            return reason;
                        }
                    }
                }
            }
            steps.append(step);
        } else if ((api == QLatin1String("Destroy") || api == QLatin1String("ChangeZone")) && targeted) {
            if (!target.card) {
                return QStringLiteral("this spell targets a card, not a player");
            }
            Step step{Step::LeaveBattlefield, {}, 0};
            if (api == QLatin1String("ChangeZone")) {
                step.destination = zoneFor(link.param(QStringLiteral("Destination")).trimmed());
                if (step.destination.isEmpty()) {
                    return QStringLiteral("ChangeZone to %1 is not resolved by the server yet")
                        .arg(link.param(QStringLiteral("Destination")));
                }
                // Forge's library positions: 0 is the top, -1 the bottom.
                step.x = link.param(QStringLiteral("LibraryPosition")).trimmed() == QLatin1String("-1") ? -1 : 0;
            } else if (isIndestructible(library, target.card)) {
                continue; // the spell still resolves; the target survives
            }
            const QString reason = leave(target.card, target.controller, step);
            if (!reason.isEmpty()) {
                return reason;
            }
            steps.append(step);
        } else if (api == QLatin1String("DealDamage") && targeted) {
            if (!target.player) {
                return QStringLiteral("damage to creatures is not modelled yet; resolve it by hand");
            }
            for (const QString &keyword : {QStringLiteral("Lifelink"), QStringLiteral("Infect")}) {
                if (face.keywords.contains(keyword)) {
                    return QStringLiteral("this spell has %1; resolve it by hand").arg(keyword);
                }
            }
            if (const Server_Card *replacer = damageReplacer(library, players)) {
                return QStringLiteral("%1 changes how damage is dealt; resolve it by hand").arg(nameOf(replacer));
            }
            if (!target.player->hasLifeCounter()) {
                return QStringLiteral("%1 has no life counter")
                    .arg(QString::fromStdString(target.player->getUserInfo()->name()));
            }
            bool ok = false;
            const int amount = link.param(QStringLiteral("NumDmg")).toInt(&ok);
            if (!ok) {
                return QStringLiteral("this spell has no damage amount the server can read");
            }
            steps.append({Step::Life, {target.player}, -amount});
        } else if (targeted) {
            return QStringLiteral("%1 with a target is not resolved by the server yet").arg(api);
        } else if (api != QLatin1String("Cleanup")) {
            return QStringLiteral("%1 is not resolved by the server yet").arg(api);
        }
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
            case Step::LeaveBattlefield:
                for (auto it = step.cards.cbegin(); it != step.cards.cend(); ++it) {
                    Server_Player *battlefield = it.key().first;
                    Server_Player *owner = it.key().second;
                    // A card can only move to another player's battlefield, so a card controlled by someone
                    // else first goes back to its owner's battlefield (as on concede), then to the owner's
                    // zone. Moving to another player gives the card a new id, so ids are read at each move.
                    if (battlefield != owner) {
                        moveCards(ges, battlefield, battlefield->getZones().value(ZoneNames::TABLE), it.value(),
                                  owner->getZones().value(ZoneNames::TABLE), 0);
                    }
                    moveCards(ges, owner, owner->getZones().value(ZoneNames::TABLE), it.value(),
                              owner->getZones().value(step.destination), step.x);
                }
                break;
        }
    }

    CardToMove spellMove;
    spellMove.set_card_id(card->getId());
    caster->moveCard(ges, stack, {&spellMove}, caster->getZones().value(ZoneNames::GRAVE), 0, 0);
    return {};
}
