#include "server_card_effects.h"

#include "server_arrow.h"
#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"
#include "server_response_containers.h"

#include <QMap>
#include <QPair>
#include <QRegularExpression>
#include <QSet>
#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/command_attach_card.pb.h>
#include <libcockatrice/protocol/pb/command_create_token.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_counter.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/rules/target_spec.h>
#include <libcockatrice/rules/valid_selector.h>
#include <libcockatrice/utility/zone_names.h>
#include <utility>

namespace
{

struct Step
{
    enum Kind
    {
        Draw,
        Life,
        LeaveBattlefield,
        Damage,
        CardCounter,
    } kind;
    QList<Server_Player *> players;
    int amount = 0;
    /// Damage, CardCounter: the permanent, whose battlefield it is on, and (CardCounter) which counter
    Server_Card *card = nullptr;
    Server_Player *controller = nullptr;
    int counterId = 0;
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

Server_Player *findLivePlayer(Server_Game *game, int playerId)
{
    auto *player = qobject_cast<Server_Player *>(game->getPlayers().value(playerId, nullptr));
    return (player && !player->getConceded()) ? player : nullptr;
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

/// The card's toughness, read from the P/T the players see, else the script's base toughness. Returns
/// false when it can't be known (a `*` toughness, or a token without P/T).
bool toughnessOf(const rules::CardScriptLibrary &library, const Server_Card *card, int &toughness)
{
    const QString pt = card->getPT();
    if (!pt.isEmpty()) {
        const int slash = pt.indexOf(QLatin1Char('/'));
        bool ok = false;
        toughness = slash < 0 ? 0 : pt.mid(slash + 1).trimmed().toInt(&ok);
        return ok;
    }
    if (card->getFaceDown()) {
        toughness = 2;
        return true;
    }
    int power = 0;
    const rules::CardFace *face = faceOf(library, card);
    return face && face->basePowerToughness(power, toughness);
}

/// The card's own script has an ability that regenerates it.
bool hasRegenerate(const rules::CardScriptLibrary &library, const Server_Card *card)
{
    const rules::CardFace *face = card->getFaceDown() ? nullptr : faceOf(library, card);
    for (const rules::ScriptAbility &a : face ? face->abilities : QList<rules::ScriptAbility>()) {
        if (a.api == QLatin1String("Regenerate")) {
            return true;
        }
    }
    return false;
}

bool hasType(const rules::CardFace *face, const QString &type)
{
    return face && face->types.split(QLatin1Char(' '), Qt::SkipEmptyParts).contains(type);
}

/// A creature for damage purposes: face-down, scripted with the Creature type, or a token with P/T.
bool isCreature(const rules::CardScriptLibrary &library, const Server_Card *card)
{
    if (card->getFaceDown()) {
        return true;
    }
    const rules::CardFace *face = faceOf(library, card);
    return face ? hasType(face, QStringLiteral("Creature")) : !card->getPT().isEmpty();
}

/// The one counter a planeswalker or battle carries, or false when it has none or several kinds.
bool loyaltyCounterOf(const rules::CardScriptLibrary &library, const Server_Card *card, int &counterId)
{
    const rules::CardFace *face = card->getFaceDown() ? nullptr : faceOf(library, card);
    if (!face || hasType(face, QStringLiteral("Creature")) ||
        !(hasType(face, QStringLiteral("Planeswalker")) || hasType(face, QStringLiteral("Battle")))) {
        return false;
    }
    if (card->getCounters().size() != 1) {
        return false;
    }
    counterId = card->getCounters().cbegin().key();
    return true;
}

ResolveSnapshotCard snapshotCard(const Server_Card *card,
                                 int controllerId,
                                 int ownerId,
                                 const QString &destinationZone = {},
                                 int destinationX = 0)
{
    ResolveSnapshotCard snap;
    snap.playerId = controllerId;
    snap.ownerId = ownerId;
    snap.cardId = card->getId();
    snap.movedCardId = card->getId();
    snap.destinationZone = destinationZone;
    snap.destinationX = destinationX;
    snap.wasToken = card->getDestroyOnZoneChange();
    snap.name = card->getName();
    snap.providerId = card->getProviderId();
    snap.x = card->getX();
    snap.y = card->getY();
    snap.faceDown = card->getFaceDown();
    snap.tapped = card->getTapped();
    snap.attacking = card->getAttacking();
    snap.doesntUntap = card->getDoesntUntap();
    snap.damage = card->getDamage();
    snap.color = card->getColor();
    snap.pt = card->getPT();
    snap.annotation = card->getAnnotation();
    snap.counters = card->getCounters();
    if (Server_Card *parent = card->getParentCard()) {
        if (parent->getZone() && parent->getZone()->getPlayer()) {
            snap.attachPlayerId = parent->getZone()->getPlayer()->getPlayerId();
            snap.attachZone = parent->getZone()->getName();
            snap.attachCardId = parent->getId();
        }
    }
    return snap;
}

void restoreCardState(Server_Player *owner,
                      const QString &zoneName,
                      Server_Card *card,
                      const ResolveSnapshotCard &snap,
                      GameEventStorage &ges)
{
    if (!card) {
        return;
    }
    const int ownerId = owner->getPlayerId();
    const int cardId = card->getId();
    if (snap.tapped && !card->getTapped()) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrTapped, QStringLiteral("1"));
    }
    if (snap.attacking && !card->getAttacking()) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrAttacking, QStringLiteral("1"));
    }
    if (snap.doesntUntap && !card->getDoesntUntap()) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrDoesntUntap, QStringLiteral("1"));
    }
    if (snap.damage > 0 && card->getDamage() != snap.damage) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrDamage, QString::number(snap.damage));
    }
    if (!snap.annotation.isEmpty() && card->getAnnotation() != snap.annotation) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrAnnotation, snap.annotation);
    }
    if (!snap.pt.isEmpty() && card->getPT() != snap.pt) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrPT, snap.pt);
    }
    if (!snap.color.isEmpty() && card->getColor() != snap.color) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrColor, snap.color);
    }
    ResponseContainer rc(0);
    for (auto it = snap.counters.cbegin(); it != snap.counters.cend(); ++it) {
        if (it.value() == 0) {
            continue;
        }
        Command_SetCardCounter cmd;
        cmd.set_zone(zoneName.toStdString());
        cmd.set_card_id(cardId);
        cmd.set_counter_id(it.key());
        cmd.set_counter_value(it.value());
        owner->cmdSetCardCounter(cmd, rc, ges);
    }
}

Server_Card *recreateToken(Server_Player *owner,
                           const QString &zoneName,
                           const ResolveSnapshotCard &snap,
                           GameEventStorage &ges)
{
    Server_CardZone *zone = owner->getZones().value(zoneName);
    if (!zone) {
        return nullptr;
    }
    QSet<int> beforeIds;
    for (const Server_Card *c : zone->getCards()) {
        beforeIds.insert(c->getId());
    }
    Command_CreateToken cmd;
    cmd.set_zone(zoneName.toStdString());
    cmd.set_card_name(snap.name.toStdString());
    cmd.set_card_provider_id(snap.providerId.toStdString());
    cmd.set_color(snap.color.toStdString());
    cmd.set_pt(snap.pt.toStdString());
    cmd.set_annotation(snap.annotation.toStdString());
    cmd.set_destroy_on_zone_change(true);
    cmd.set_face_down(snap.faceDown);
    cmd.set_x(snap.x);
    cmd.set_y(snap.y);
    ResponseContainer rc(0);
    if (owner->cmdCreateToken(cmd, rc, ges) != Response::RespOk) {
        return nullptr;
    }
    for (Server_Card *c : zone->getCards()) {
        if (!beforeIds.contains(c->getId())) {
            return c;
        }
    }
    return nullptr;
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

QString CardEffectResolver::resolve(Server_Card *card,
                                    Server_CardZone *stack,
                                    GameEventStorage &ges,
                                    ResolveRecord *recordOut)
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
    QMap<Server_Card *, int> plannedDamage;
    QList<Server_Card *> damageOrder;
    QMap<Server_Card *, Server_Player *> damageController;
    bool lethalPhase = false;
    auto leave = [&](Server_Card *permanent, Server_Player *battlefield, Step &step) {
        if (leaving.contains(permanent)) {
            return QStringLiteral("%1 would leave the battlefield twice; resolve it by hand").arg(nameOf(permanent));
        }
        if (!lethalPhase && plannedDamage.contains(permanent)) {
            return QStringLiteral("%1 is damaged and would also leave the battlefield; resolve it by hand")
                .arg(nameOf(permanent));
        }
        Server_Player *owner = nullptr;
        const QString reason = findOwner(game, permanent, battlefield, owner);
        if (reason.isEmpty()) {
            leaving.insert(permanent);
            step.cards[{battlefield, owner}].append(permanent);
        }
        return reason;
    };
    // Damage: creatures are marked (and, below, destroyed when it is lethal), planeswalkers and battles lose
    // their one loyalty or defense counter. Nothing in the chain moves the damaged cards before the end.
    auto damageRefusal = [&]() {
        for (const QString &keyword : face.keywords) {
            const QString name = keyword.section(QLatin1Char(':'), 0, 0).trimmed();
            for (const QString &banned : {QStringLiteral("Lifelink"), QStringLiteral("Infect"),
                                          QStringLiteral("Wither"), QStringLiteral("Deathtouch")}) {
                if (name == banned) {
                    return QStringLiteral("this spell has %1; resolve it by hand").arg(banned);
                }
            }
        }
        if (const Server_Card *replacer = damageReplacer(library, players)) {
            return QStringLiteral("%1 changes how damage is dealt; resolve it by hand").arg(nameOf(replacer));
        }
        return QString();
    };
    auto damageCard = [&](Server_Card *permanent, Server_Player *battlefield, int amount) {
        if (leaving.contains(permanent)) {
            return QStringLiteral("%1 would be damaged after leaving the battlefield; resolve it by hand")
                .arg(nameOf(permanent));
        }
        int counterId = 0;
        if (isCreature(library, permanent)) {
            if (amount > 0) {
                if (!plannedDamage.contains(permanent)) {
                    damageOrder.append(permanent);
                    damageController.insert(permanent, battlefield);
                }
                plannedDamage[permanent] += amount;
                Step step{Step::Damage, {}, amount};
                step.card = permanent;
                step.controller = battlefield;
                steps.append(step);
            }
            return QString();
        }
        if (loyaltyCounterOf(library, permanent, counterId)) {
            Step step{Step::CardCounter, {}, amount};
            step.card = permanent;
            step.controller = battlefield;
            step.counterId = counterId;
            steps.append(step);
            return QString();
        }
        const rules::CardFace *permanentFace = permanent->getFaceDown() ? nullptr : faceOf(library, permanent);
        if (permanentFace && (hasType(permanentFace, QStringLiteral("Planeswalker")) ||
                              hasType(permanentFace, QStringLiteral("Battle")))) {
            return QStringLiteral("%1 needs exactly one kind of counter to take damage; resolve it by hand")
                .arg(nameOf(permanent));
        }
        return QStringLiteral("%1 is not a creature, planeswalker or battle; resolve it by hand").arg(nameOf(permanent));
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
        } else if (api == QLatin1String("DealDamage") || api == QLatin1String("DamageAll")) {
            const QString refusal = damageRefusal();
            if (!refusal.isEmpty()) {
                return refusal;
            }
            bool ok = false;
            const int amount = link.param(QStringLiteral("NumDmg")).toInt(&ok);
            if (!ok) {
                return QStringLiteral("this spell has no damage amount the server can read");
            }
            auto damagePlayers = [&](const QList<Server_Player *> &affected) {
                for (const Server_Player *p : affected) {
                    if (!p->hasLifeCounter()) {
                        return QStringLiteral("%1 has no life counter")
                            .arg(QString::fromStdString(p->getUserInfo()->name()));
                    }
                }
                steps.append({Step::Life, affected, -amount});
                return QString();
            };
            QString reason;
            if (api == QLatin1String("DamageAll")) {
                if (link.has(QStringLiteral("ValidCards"))) {
                    const QString valid = link.param(QStringLiteral("ValidCards"));
                    const rules::ValidSelector selector = rules::ValidSelector::parse(valid);
                    for (Server_Player *p : players) {
                        Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
                        for (Server_Card *permanent : table ? table->getCards() : QList<Server_Card *>()) {
                            const rules::Match m = selector.matches(factsOf(library, permanent, p == caster));
                            if (m == rules::Match::Unknown) {
                                return QStringLiteral("can't tell whether %1 is %2; resolve it by hand")
                                    .arg(nameOf(permanent), valid);
                            }
                            if (m == rules::Match::Yes) {
                                reason = damageCard(permanent, p, amount);
                                if (!reason.isEmpty()) {
                                    return reason;
                                }
                            }
                        }
                    }
                }
                if (link.has(QStringLiteral("ValidPlayers"))) {
                    reason = damagePlayers(definedPlayers(link.param(QStringLiteral("ValidPlayers")).trimmed()));
                }
            } else if (targeted && target.card) {
                reason = damageCard(target.card, target.controller, amount);
            } else if (targeted && target.player) {
                reason = damagePlayers({target.player});
            } else if (targeted) {
                // no player and no card: nothing to damage
            } else {
                reason = damagePlayers(definedPlayers(defined));
            }
            if (!reason.isEmpty()) {
                return reason;
            }
        } else if (targeted) {
            return QStringLiteral("%1 with a target is not resolved by the server yet").arg(api);
        } else if (api != QLatin1String("Cleanup")) {
            return QStringLiteral("%1 is not resolved by the server yet").arg(api);
        }
    }

    // Lethal damage: state-based actions are only checked once the whole chain is done, so creatures with
    // marked + new damage at or above their toughness leave in one last step, which undo brings back.
    struct Flag
    {
        Server_Card *card;
        QString reason;
    };
    QList<Flag> flags;
    QSet<const Server_Card *> killed;
    {
        lethalPhase = true;
        Step lethal{Step::LeaveBattlefield, {}, 0};
        for (Server_Card *creature : damageOrder) {
            int toughness = 0;
            const int total = creature->getDamage() + plannedDamage.value(creature);
            if (!toughnessOf(library, creature, toughness)) {
                flags.append({creature, QStringLiteral("its toughness is not known")});
            } else if (total >= toughness) {
                if (isIndestructible(library, creature)) {
                    flags.append({creature, QStringLiteral("it is indestructible")});
                } else if (hasRegenerate(library, creature)) {
                    flags.append({creature, QStringLiteral("it can regenerate")});
                } else {
                    const QString reason = leave(creature, damageController.value(creature), lethal);
                    if (reason.isEmpty()) {
                        killed.insert(creature);
                    } else {
                        flags.append({creature, reason});
                    }
                }
            }
        }
        if (!lethal.cards.isEmpty()) {
            steps.append(lethal);
        }
    }

    ResolveRecord record;
    record.casterPlayerId = caster->getPlayerId();
    record.spellCardId = card->getId();
    record.spellName = card->getFaceDown() ? QString() : card->getName();
    record.spellWasToken = card->getDestroyOnZoneChange();
    record.originalStackIndex = qMax(0, stack->getCards().indexOf(card));
    record.spellSnapshot = snapshotCard(card, caster->getPlayerId(), caster->getPlayerId(), ZoneNames::GRAVE, 0);

    QMap<const Server_Card *, int> dealt; // damage actually marked by this resolve, per card
    QList<Event_GameLogNotice> notices;
    for (const Step &step : steps) {
        switch (step.kind) {
            case Step::Damage: {
                const int before = step.card->getDamage();
                step.controller->setCardAttrHelper(ges, step.controller->getPlayerId(), ZoneNames::TABLE,
                                                   step.card->getId(), AttrDamage,
                                                   QString::number(before + step.amount));
                const int delta = step.card->getDamage() - before;
                dealt[step.card] += delta;
                if (delta > 0 && !killed.contains(step.card)) {
                    ResolveUndoStep undoStep;
                    undoStep.kind = ResolveUndoStep::Damage;
                    undoStep.playerId = step.controller->getPlayerId();
                    undoStep.cardId = step.card->getId();
                    undoStep.delta = delta;
                    record.steps.append(undoStep);
                }
                break;
            }
            case Step::CardCounter: {
                const int before = step.card->getCounter(step.counterId);
                Command_SetCardCounter cmd;
                cmd.set_zone(ZoneNames::TABLE);
                cmd.set_card_id(step.card->getId());
                cmd.set_counter_id(step.counterId);
                cmd.set_counter_value(qMax(0, before - step.amount));
                ResponseContainer rc(0);
                step.controller->cmdSetCardCounter(cmd, rc, ges);
                const int delta = step.card->getCounter(step.counterId) - before;
                if (delta != 0) {
                    ResolveUndoStep undoStep;
                    undoStep.kind = ResolveUndoStep::CardCounter;
                    undoStep.playerId = step.controller->getPlayerId();
                    undoStep.cardId = step.card->getId();
                    undoStep.counterId = step.counterId;
                    undoStep.delta = delta;
                    record.steps.append(undoStep);
                }
                if (before > 0 && step.card->getCounter(step.counterId) == 0) {
                    Event_GameLogNotice notice;
                    notice.set_notice_type(Event_GameLogNotice::LOYALTY_ZERO);
                    notice.set_card_id(step.card->getId());
                    notice.set_card_name(nameOf(step.card).toStdString());
                    notices.append(notice);
                }
                break;
            }
            case Step::Draw:
                for (Server_Player *p : step.players) {
                    Server_CardZone *hand = p->getZones().value(ZoneNames::HAND);
                    QSet<int> beforeIds;
                    if (hand) {
                        for (const Server_Card *c : hand->getCards()) {
                            beforeIds.insert(c->getId());
                        }
                    }
                    p->drawCards(ges, step.amount);
                    ResolveUndoStep undoStep;
                    undoStep.kind = ResolveUndoStep::Draw;
                    undoStep.playerId = p->getPlayerId();
                    if (hand) {
                        for (const Server_Card *c : hand->getCards()) {
                            if (!beforeIds.contains(c->getId())) {
                                undoStep.drawnCardIds.append(c->getId());
                            }
                        }
                    }
                    if (!undoStep.drawnCardIds.isEmpty()) {
                        record.steps.append(undoStep);
                    }
                }
                break;
            case Step::Life:
                for (Server_Player *p : step.players) {
                    const int before = p->getLifeTotal();
                    p->changeLife(step.amount, ges);
                    const int delta = p->getLifeTotal() - before;
                    if (delta != 0) {
                        ResolveUndoStep undoStep;
                        undoStep.kind = ResolveUndoStep::Life;
                        undoStep.playerId = p->getPlayerId();
                        undoStep.lifeDelta = delta;
                        record.steps.append(undoStep);
                    }
                }
                break;
            case Step::LeaveBattlefield: {
                QSet<QPair<int, int>> leavingSet;
                for (auto it = step.cards.cbegin(); it != step.cards.cend(); ++it) {
                    const int controllerId = it.key().first->getPlayerId();
                    for (const Server_Card *permanent : it.value()) {
                        leavingSet.insert({controllerId, permanent->getId()});
                    }
                }
                ResolveUndoStep undoStep;
                undoStep.kind = ResolveUndoStep::LeaveBattlefield;
                for (auto it = step.cards.cbegin(); it != step.cards.cend(); ++it) {
                    Server_Player *battlefield = it.key().first;
                    Server_Player *owner = it.key().second;
                    const int batchStart = undoStep.leftBattlefield.size();
                    for (Server_Card *permanent : it.value()) {
                        undoStep.leftBattlefield.append(snapshotCard(permanent, battlefield->getPlayerId(),
                                                                     owner->getPlayerId(), step.destination, step.x));
                        // Damage this resolve marked is undone with the move; what was there before comes back.
                        undoStep.leftBattlefield.last().damage =
                            qMax(0, permanent->getDamage() - dealt.value(permanent, 0));
                        for (Server_Card *attached : permanent->getAttachedCards()) {
                            if (attached->getZone() && attached->getZone()->getPlayer()) {
                                const int attOwner = attached->getZone()->getPlayer()->getPlayerId();
                                if (!leavingSet.contains({attOwner, attached->getId()})) {
                                    undoStep.detachedAttachments.append(
                                        {attOwner, attached->getId(), battlefield->getPlayerId(), permanent->getId()});
                                }
                            }
                        }
                    }
                    // A card can only move to another player's battlefield, so a card controlled by someone
                    // else first goes back to its owner's battlefield (as on concede), then to the owner's
                    // zone. Moving to another player gives the card a new id, so ids are read at each move.
                    if (battlefield != owner) {
                        moveCards(ges, battlefield, battlefield->getZones().value(ZoneNames::TABLE), it.value(),
                                  owner->getZones().value(ZoneNames::TABLE), 0);
                    }
                    moveCards(ges, owner, owner->getZones().value(ZoneNames::TABLE), it.value(),
                              owner->getZones().value(step.destination), step.x);
                    // Record each surviving card's post-move id on its owner's destination zone.
                    for (int k = 0; k < it.value().size(); ++k) {
                        ResolveSnapshotCard &snap = undoStep.leftBattlefield[batchStart + k];
                        if (!snap.wasToken && step.destination != QLatin1String(ZoneNames::DECK)) {
                            snap.movedCardId = it.value().at(k)->getId();
                        }
                    }
                }
                if (!undoStep.leftBattlefield.isEmpty()) {
                    record.steps.append(undoStep);
                }
                break;
            }
        }
    }

    for (const Flag &flag : flags) {
        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::LETHAL_DAMAGE);
        notice.set_card_id(flag.card->getId());
        notice.set_card_name(nameOf(flag.card).toStdString());
        notice.set_value(flag.card->getDamage());
        notice.set_reason(flag.reason.toStdString());
        notices.append(notice);
    }
    for (const Event_GameLogNotice &notice : notices) {
        ges.enqueueGameEvent(notice, caster->getPlayerId());
    }

    CardToMove spellMove;
    spellMove.set_card_id(card->getId());
    caster->moveCard(ges, stack, {&spellMove}, caster->getZones().value(ZoneNames::GRAVE), 0, 0);

    if (recordOut) {
        *recordOut = std::move(record);
    }
    return {};
}

QString CardEffectResolver::undo(Server_Game *game, const ResolveRecord &record, GameEventStorage &ges)
{
    // Phase 1: check every precondition before mutating anything.
    Server_Player *caster = findLivePlayer(game, record.casterPlayerId);
    if (!caster) {
        return QStringLiteral("the caster is no longer in the game");
    }
    Server_CardZone *casterStack = caster->getZones().value(ZoneNames::STACK);
    Server_CardZone *casterGrave = caster->getZones().value(ZoneNames::GRAVE);
    if (!casterStack || !casterGrave) {
        return QStringLiteral("caster zones are unavailable");
    }
    if (!record.spellWasToken && !casterGrave->getCard(record.spellCardId)) {
        return QStringLiteral("%1 is no longer in the graveyard")
            .arg(record.spellName.isEmpty() ? QStringLiteral("the resolved spell") : record.spellName);
    }

    for (const ResolveUndoStep &step : record.steps) {
        switch (step.kind) {
            case ResolveUndoStep::Draw: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                if (!p) {
                    return QStringLiteral("an affected player is no longer in the game");
                }
                Server_CardZone *hand = p->getZones().value(ZoneNames::HAND);
                Server_CardZone *deck = p->getZones().value(ZoneNames::DECK);
                if (!hand || !deck) {
                    return QStringLiteral("%1's zones are unavailable").arg(p->getPlayerName());
                }
                for (int cardId : step.drawnCardIds) {
                    if (!hand->getCard(cardId)) {
                        return QStringLiteral("a card drawn by %1 is no longer in hand").arg(p->getPlayerName());
                    }
                }
                break;
            }
            case ResolveUndoStep::Life: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                if (!p) {
                    return QStringLiteral("an affected player is no longer in the game");
                }
                if (!p->hasLifeCounter()) {
                    return QStringLiteral("%1 has no life counter").arg(p->getPlayerName());
                }
                break;
            }
            case ResolveUndoStep::Damage:
                break; // damage that is gone (turn change, card moved by hand) is skipped, not a refusal
            case ResolveUndoStep::CardCounter: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
                if (!table || !table->getCard(step.cardId)) {
                    return QStringLiteral("a damaged planeswalker or battle is no longer on the battlefield");
                }
                break;
            }
            case ResolveUndoStep::LeaveBattlefield: {
                for (const ResolveSnapshotCard &snap : step.leftBattlefield) {
                    Server_Player *controller = findLivePlayer(game, snap.playerId);
                    Server_Player *owner = findLivePlayer(game, snap.ownerId);
                    if (!controller || !owner) {
                        return QStringLiteral("an affected player is no longer in the game");
                    }
                    const QString destName =
                        snap.destinationZone.isEmpty() ? QString::fromLatin1(ZoneNames::GRAVE) : snap.destinationZone;
                    Server_CardZone *destZone = owner->getZones().value(destName);
                    Server_CardZone *controllerTable = controller->getZones().value(ZoneNames::TABLE);
                    if (!destZone || !controllerTable) {
                        return QStringLiteral("%1's zones are unavailable").arg(owner->getPlayerName());
                    }
                    if (!snap.wasToken) {
                        if (destName == QLatin1String(ZoneNames::DECK)) {
                            const QList<Server_Card *> &deckCards = destZone->getCards();
                            const int idx = snap.destinationX == -1 ? deckCards.size() - 1 : 0;
                            if (deckCards.isEmpty() || idx < 0 || deckCards.at(idx)->getName() != snap.name) {
                                return QStringLiteral("%1 is no longer at its expected position in %2's library")
                                    .arg(snap.name, owner->getPlayerName());
                            }
                        } else if (!destZone->getCard(snap.movedCardId)) {
                            return QStringLiteral("%1 is no longer in %2's %3")
                                .arg(snap.name, owner->getPlayerName(), destName);
                        }
                    }
                }
                break;
            }
        }
    }

    // Phase 2: apply exact inverse operations in reverse order.
    if (record.spellWasToken) {
        Server_Card *restoredSpell = recreateToken(caster, ZoneNames::STACK, record.spellSnapshot, ges);
        restoreCardState(caster, ZoneNames::STACK, restoredSpell, record.spellSnapshot, ges);
    } else {
        CardToMove spellReturn;
        spellReturn.set_card_id(record.spellCardId);
        spellReturn.set_face_down(record.spellSnapshot.faceDown);
        const int stackPos = qMin(record.originalStackIndex, casterStack->getCards().size());
        caster->moveCard(ges, casterGrave, {&spellReturn}, casterStack, stackPos, 0, false);
        restoreCardState(caster, ZoneNames::STACK, casterStack->getCard(record.spellCardId), record.spellSnapshot, ges);
    }

    for (int i = record.steps.size() - 1; i >= 0; --i) {
        const ResolveUndoStep &step = record.steps.at(i);
        switch (step.kind) {
            case ResolveUndoStep::LeaveBattlefield: {
                // Map original (controllerId, cardId) -> restored card id (tokens, library cards,
                // and stolen cards moving back to another player's table receive a fresh id).
                QMap<QPair<int, int>, int> restoredIds;
                for (const ResolveSnapshotCard &snap : step.leftBattlefield) {
                    Server_Player *controller = findLivePlayer(game, snap.playerId);
                    Server_Player *owner = findLivePlayer(game, snap.ownerId);
                    const QString destName =
                        snap.destinationZone.isEmpty() ? QString::fromLatin1(ZoneNames::GRAVE) : snap.destinationZone;
                    Server_CardZone *destZone = owner->getZones().value(destName);
                    Server_CardZone *controllerTable = controller->getZones().value(ZoneNames::TABLE);
                    Server_Card *restored = nullptr;
                    if (snap.wasToken) {
                        restored = recreateToken(controller, ZoneNames::TABLE, snap, ges);
                    } else {
                        QSet<int> beforeIds;
                        for (const Server_Card *c : controllerTable->getCards()) {
                            beforeIds.insert(c->getId());
                        }
                        CardToMove ret;
                        if (destName == QLatin1String(ZoneNames::DECK)) {
                            const int idx = snap.destinationX == -1 ? destZone->getCards().size() - 1 : 0;
                            ret.set_card_id(idx);
                        } else {
                            ret.set_card_id(snap.movedCardId);
                        }
                        ret.set_face_down(snap.faceDown);
                        ret.set_tapped(snap.tapped);
                        if (!snap.pt.isEmpty()) {
                            ret.set_pt(snap.pt.toStdString());
                        }
                        owner->moveCard(ges, destZone, {&ret}, controllerTable, snap.x, snap.y, false);
                        for (Server_Card *c : controllerTable->getCards()) {
                            if (!beforeIds.contains(c->getId())) {
                                restored = c;
                                break;
                            }
                        }
                        if (!restored) {
                            restored = controllerTable->getCard(snap.movedCardId);
                        }
                    }
                    if (restored) {
                        restoreCardState(controller, ZoneNames::TABLE, restored, snap, ges);
                        restoredIds.insert({snap.playerId, snap.cardId}, restored->getId());
                    }
                }

                // Re-attach cards that were attached to permanents that left the battlefield
                // (both affected auras and surviving equipment/auras).
                ResponseContainer rc(0);
                for (const ResolveSnapshotCard &snap : step.leftBattlefield) {
                    if (snap.attachPlayerId < 0 || snap.attachCardId < 0 || snap.attachZone != ZoneNames::TABLE) {
                        continue;
                    }
                    const int newChildId = restoredIds.value({snap.playerId, snap.cardId}, -1);
                    const int newParentId =
                        restoredIds.value({snap.attachPlayerId, snap.attachCardId}, snap.attachCardId);
                    Server_Player *childOwner = findLivePlayer(game, snap.playerId);
                    Server_Player *parentOwner = findLivePlayer(game, snap.attachPlayerId);
                    if (!childOwner || !parentOwner || newChildId < 0) {
                        continue;
                    }
                    Server_CardZone *parentTable = parentOwner->getZones().value(ZoneNames::TABLE);
                    if (parentTable && parentTable->getCard(newParentId)) {
                        Command_AttachCard cmd;
                        cmd.set_start_zone(ZoneNames::TABLE);
                        cmd.set_card_id(newChildId);
                        cmd.set_target_player_id(snap.attachPlayerId);
                        cmd.set_target_zone(ZoneNames::TABLE);
                        cmd.set_target_card_id(newParentId);
                        childOwner->cmdAttachCard(cmd, rc, ges);
                    }
                }
                for (const ResolveDetachedAttachment &att : step.detachedAttachments) {
                    Server_Player *attOwner = findLivePlayer(game, att.attachedPlayerId);
                    Server_Player *parentOwner = findLivePlayer(game, att.parentPlayerId);
                    const int newParentId = restoredIds.value({att.parentPlayerId, att.parentCardId}, -1);
                    if (!attOwner || !parentOwner || newParentId < 0) {
                        continue;
                    }
                    Server_CardZone *attTable = attOwner->getZones().value(ZoneNames::TABLE);
                    Server_CardZone *parentTable = parentOwner->getZones().value(ZoneNames::TABLE);
                    if (attTable && attTable->getCard(att.attachedCardId) && parentTable &&
                        parentTable->getCard(newParentId)) {
                        Command_AttachCard cmd;
                        cmd.set_start_zone(ZoneNames::TABLE);
                        cmd.set_card_id(att.attachedCardId);
                        cmd.set_target_player_id(att.parentPlayerId);
                        cmd.set_target_zone(ZoneNames::TABLE);
                        cmd.set_target_card_id(newParentId);
                        attOwner->cmdAttachCard(cmd, rc, ges);
                    }
                }
                break;
            }
            case ResolveUndoStep::Life: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                p->changeLife(-step.lifeDelta, ges);
                break;
            }
            case ResolveUndoStep::Damage: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
                const Server_Card *c = table ? table->getCard(step.cardId) : nullptr;
                if (c && c->getDamage() > 0) {
                    p->setCardAttrHelper(ges, p->getPlayerId(), ZoneNames::TABLE, step.cardId, AttrDamage,
                                         QString::number(qMax(0, c->getDamage() - step.delta)));
                }
                break;
            }
            case ResolveUndoStep::CardCounter: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
                const Server_Card *c = table ? table->getCard(step.cardId) : nullptr;
                if (c) {
                    Command_SetCardCounter cmd;
                    cmd.set_zone(ZoneNames::TABLE);
                    cmd.set_card_id(step.cardId);
                    cmd.set_counter_id(step.counterId);
                    cmd.set_counter_value(qMax(0, c->getCounter(step.counterId) - step.delta));
                    ResponseContainer rc(0);
                    p->cmdSetCardCounter(cmd, rc, ges);
                }
                break;
            }
            case ResolveUndoStep::Draw: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                Server_CardZone *hand = p->getZones().value(ZoneNames::HAND);
                Server_CardZone *deck = p->getZones().value(ZoneNames::DECK);
                // Put cards back on top of library in reverse draw order so the library's top
                // order matches what it was before the resolve.
                for (int k = step.drawnCardIds.size() - 1; k >= 0; --k) {
                    const int cardId = step.drawnCardIds.at(k);
                    CardToMove ret;
                    ret.set_card_id(cardId);
                    p->moveCard(ges, hand, {&ret}, deck, 0, 0, false, false);
                    p->forgetDrawnCard(cardId);
                }
                break;
            }
        }
    }

    return {};
}
