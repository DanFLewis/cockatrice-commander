#include "server_card_effects.h"

#include "effect_handler.h"
#include "server_arrow.h"
#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"
#include <libcockatrice/protocol/pb/event_set_card_counter.pb.h>
#include "server_response_containers.h"
#include "server_rules_support.h"

#include <QMap>
#include <QPair>
#include <QRegularExpression>
#include <QSet>
#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/command_attach_card.pb.h>
#include <libcockatrice/protocol/pb/command_create_token.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_set_designation.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_counter.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/response_valid_targets.pb.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/effect_registry.h>
#include <libcockatrice/rules/parsed_specs.h>
#include <libcockatrice/rules/replacement_spec.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/rules/target_spec.h>
#include <libcockatrice/rules/token_effect.h>
#include <libcockatrice/rules/valid_selector.h>
#include <libcockatrice/utility/zone_names.h>
#include <utility>

using serverrules::factsOf;
using serverrules::chooseFace;
using serverrules::FaceChoice;
using serverrules::faceOf;
using serverrules::livePlayers;

namespace
{

/** Most tokens one resolve may create; a typo'd amount must not flood the table. */
constexpr int MAX_TOKENS_PER_RESOLVE = 100;

struct Step
{
    enum Kind
    {
        Draw,
        Life,
        LeaveBattlefield,
        Mill,
        Designation,
        Damage,
        CardCounter,
        NamedCounter,
        CreateTokens,
        Discard,
        Pump,
        Counter,
        Handler,
    } kind;
    QList<Server_Player *> players = {};
    int amount = 0;
    /// Damage, CardCounter: the permanent (Counter: the spell on the stack of `controller`), whose battlefield it is on, and (CardCounter) which counter
    Server_Card *card = nullptr;
    Server_Player *controller = nullptr;
    int counterId = 0;
    /// Discard: the chosen cards in players.first()'s hand
    QList<Server_Card *> discarded = {};
    /// NamedCounter: the counter's name (Forge's or ours) and, in amount, the signed change to make
    QString counterType = {};
    /// LeaveBattlefield: cards keyed by (battlefield they are on, owner whose zone they go to)
    QMap<std::pair<Server_Player *, Server_Player *>, QList<Server_Card *>> cards = {};
    /// LeaveBattlefield: the owner's zone the cards go to, and where in it (-1 is the bottom)
    QString destination = ZoneNames::GRAVE;
    int x = 0;
    /// Designation: a Command_SetDesignation::Designation value
    int designation = 0;
    /** CreateTokens: token script names and how many of each, and whether they enter tapped */
    QList<std::pair<QString, int>> tokens = {};
    bool tapped = false;
    /// Pump: the until-end-of-turn buffs to add
    QList<EndOfTurnBuff> buffs = {};
    /// Handler: an effect planned by a registered EffectHandler
    std::shared_ptr<PlannedEffect> effect = {};
};

/// The one target an arrow from the spell points at.
struct Target
{
    Server_Player *player = nullptr;
    Server_Card *card = nullptr;
    Server_Player *controller = nullptr; ///< whose battlefield the card is on
};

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
    if (card->isOfferedTrigger()) {
        snap.offeredTrigger = card->getOfferedTrigger();
        if (const Server_Card *source = card->getOfferedTriggerSource()) {
            snap.offeredTriggerSourceId = source->getId();
            if (source->getZone() && source->getZone()->getPlayer()) {
                snap.offeredTriggerSourcePlayerId = source->getZone()->getPlayer()->getPlayerId();
            }
        }
    }
    snap.name = card->getName();
    snap.activeFace = card->getActiveFace();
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
    snap.basePT = card->getBasePT();
    snap.ptOverride = card->getPtOverride();
    snap.annotation = card->getAnnotation();
    snap.counters = card->getCounters();
    snap.counterTypes = card->getCounterTypes();
    snap.tokenScript = card->getTokenScript();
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
    if (zoneName == ZoneNames::TABLE) {
        // Entering the battlefield made the P/T the card was sent with its base; put the real base back.
        card->setBasePT(snap.basePT);
        card->setPtOverride(snap.ptOverride);
    }
    if (!snap.activeFace.isEmpty() && card->getActiveFace() != snap.activeFace) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrActiveFace, snap.activeFace);
    }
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
        if (const QString type = snap.counterTypes.value(it.key()); !type.isEmpty()) {
            // Restore under the original id as well as the type, so ids stay stable across undo.
            Event_SetCardCounter event;
            event.set_zone_name(zoneName.toStdString());
            event.set_card_id(cardId);
            if (card->setCounterWithType(it.key(), type, it.value(), &event)) {
                ges.enqueueGameEvent(event, ownerId);
            }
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
    cmd.set_pt((snap.basePT.isEmpty() ? snap.pt : snap.basePT).toStdString());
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
            c->setTokenScript(snap.tokenScript);
            if (snap.offeredTrigger >= 0) {
                Server_Card *source = nullptr;
                if (Server_Player *sourceController = findLivePlayer(owner->getGame(), snap.offeredTriggerSourcePlayerId)) {
                    if (Server_CardZone *table = sourceController->getZones().value(ZoneNames::TABLE)) {
                        source = table->getCard(snap.offeredTriggerSourceId);
                    }
                }
                c->setOfferedTrigger(snap.offeredTrigger, source);
            }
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

enum class Legality
{
    Legal,
    Illegal,
    Unknown, ///< the server can't tell; resolve refuses and the query leaves the card unmarked
};

/// Whether @p player can be targeted by a spell with @p spec (written as @p valid). Fills @p reason when not.
Legality playerTargetLegality(const rules::TargetSpec &spec,
                              const QString &valid,
                              const Server_Player *caster,
                              const Server_Player *player,
                              QString &reason)
{
    if (spec.players == rules::TargetSpec::None) {
        reason = QStringLiteral("this spell can't target a player (%1)").arg(valid);
        return Legality::Illegal;
    }
    if (player->getConceded()) {
        reason = QStringLiteral("the targeted player has left the game");
        return Legality::Illegal;
    }
    if (spec.players == rules::TargetSpec::OpponentsOnly && player == caster) {
        reason = QStringLiteral("this spell targets an opponent, not you");
        return Legality::Illegal;
    }
    return Legality::Legal;
}

/// Whether @p card can be targeted by a spell with @p spec (written as @p valid): it must be on a live
/// player's battlefield, match the selector and not have Shroud or (for opponents) Hexproof. Fills
/// @p reason when not. @p controller receives whose battlefield it is on, when known.
Legality cardTargetLegality(const rules::CardScriptLibrary &library,
                            const Server_Player *caster,
                            const rules::TargetSpec &spec,
                            const QString &valid,
                            const Server_Card *card,
                            Server_Player *&controller,
                            QString &reason,
                            const Server_Card *source = nullptr)
{
    Server_CardZone *zone = card->getZone();
    if (!zone || zone->getName() != QLatin1String(ZoneNames::TABLE)) {
        reason = QStringLiteral("%1 is not on the battlefield").arg(nameOf(card));
        return Legality::Illegal;
    }
    controller = dynamic_cast<Server_Player *>(zone->getPlayer());
    if (!controller || controller->getConceded()) {
        reason = QStringLiteral("the controller of %1 has left the game; resolve it by hand").arg(nameOf(card));
        return Legality::Unknown;
    }
    const rules::Match m = spec.cards.matches(factsOf(library, card, controller == caster, source && card == source));
    if (m == rules::Match::No) {
        reason = QStringLiteral("%1 is not a legal target (%2)").arg(nameOf(card), valid);
        return Legality::Illegal;
    }
    if (m == rules::Match::Unknown) {
        reason = QStringLiteral("can't tell whether %1 is %2; resolve it by hand").arg(nameOf(card), valid);
        return Legality::Unknown;
    }
    // Keywords that stop targeting are only read from the card's own script; granted ones are not seen.
    const rules::CardFace *face = card->getFaceDown() ? nullptr : faceOf(library, card);
    for (const QString &keyword : face ? face->keywords : QStringList()) {
        const QString name = keyword.section(QLatin1Char(':'), 0, 0).trimmed();
        if (name == QLatin1String("Shroud") || (name.startsWith(QLatin1String("Hexproof")) && controller != caster)) {
            reason = QStringLiteral("%1 has %2 and can't be targeted").arg(nameOf(card), name);
            return Legality::Illegal;
        }
        if (name.startsWith(QLatin1String("Protection")) || name.startsWith(QLatin1String("Ward"))) {
            reason = QStringLiteral("%1 has %2; resolve it by hand").arg(nameOf(card), name);
            return Legality::Unknown;
        }
    }
    return Legality::Legal;
}

/// The card's own script says it can't be countered: `K:CantBeCountered` or `R:Event$ Counter | ValidCard$ Card.Self`
/// (Abrupt Decay). Effects that grant this to other spells (Cavern of Souls, Dovin's Veto) are not seen.
bool cantBeCountered(const rules::CardScriptLibrary &library, const Server_Card *card)
{
    const rules::CardFace *face = card->getFaceDown() ? nullptr : faceOf(library, card);
    if (!face) {
        return false;
    }
    for (const QString &keyword : face->keywords) {
        if (keyword.section(QLatin1Char(':'), 0, 0).trimmed() == QLatin1String("CantBeCountered")) {
            return true;
        }
    }
    for (const rules::ScriptAbility &r : face->replacements) {
        if (r.api == QLatin1String("Counter") && r.param(QStringLiteral("ValidCard")).trimmed() == QLatin1String("Card.Self")) {
            return true;
        }
    }
    return false;
}

/// Whether @p card can be countered by the counterspell @p source (which @p caster cast), written as @p valid:
/// it must be a spell on a live player's stack other than @p source, match the selector and be counterable.
/// Fills @p reason when not. @p controller receives whose stack it is on, when known.
Legality stackTargetLegality(const rules::CardScriptLibrary &library,
                             const Server_Player *caster,
                             const rules::TargetSpec &spec,
                             const QString &valid,
                             const Server_Card *card,
                             const Server_Card *source,
                             Server_Player *&controller,
                             QString &reason)
{
    Server_CardZone *zone = card->getZone();
    if (!zone || zone->getName() != QLatin1String(ZoneNames::STACK)) {
        reason = QStringLiteral("%1 is not on the stack").arg(nameOf(card));
        return Legality::Illegal;
    }
    if (card == source) {
        reason = QStringLiteral("%1 can't counter itself").arg(nameOf(card));
        return Legality::Illegal;
    }
    controller = dynamic_cast<Server_Player *>(zone->getPlayer());
    if (!controller || controller->getConceded()) {
        reason = QStringLiteral("the controller of %1 has left the game; resolve it by hand").arg(nameOf(card));
        return Legality::Unknown;
    }
    if (card->isOfferedTrigger()) {
        reason = QStringLiteral("%1 is an ability, not a spell").arg(nameOf(card));
        return Legality::Illegal;
    }
    const rules::Match m = spec.cards.matches(factsOf(library, card, controller == caster, false));
    if (m == rules::Match::No) {
        reason = QStringLiteral("%1 is not a legal target (%2)").arg(nameOf(card), valid);
        return Legality::Illegal;
    }
    if (m == rules::Match::Unknown) {
        reason = QStringLiteral("can't tell whether %1 is %2; resolve it by hand").arg(nameOf(card), valid);
        return Legality::Unknown;
    }
    if (cantBeCountered(library, card)) {
        reason = QStringLiteral("%1 can't be countered").arg(nameOf(card));
        return Legality::Illegal;
    }
    return Legality::Legal;
}

/// Reads the target of @p link from the caster's arrows that start at @p spell. Arrows give one
/// target with no slots or amounts, so exactly one arrow is needed. Returns the reason there is no
/// legal target, or an empty string.
QString findTarget(const rules::CardScriptLibrary &library,
                   Server_Player *caster,
                   const Server_Card *spell,
                   const Server_Card *source,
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
        QString reason;
        if (playerTargetLegality(spec, valid, caster, player, reason) != Legality::Legal) {
            return reason;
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
    Server_Player *controller = nullptr;
    QString reason;
    const Legality legality = link.api == QLatin1String("Counter")
                                  ? stackTargetLegality(library, caster, spec, valid, card, spell, controller, reason)
                                  : cardTargetLegality(library, caster, spec, valid, card, controller, reason, source);
    if (legality != Legality::Legal) {
        return reason;
    }
    target.card = card;
    target.controller = controller;
    return {};
}

/// Forge's name for one of our zones, for matching `Origin$` / `Destination$`.
QString forgeZone(const QString &zone)
{
    if (zone == QLatin1String(ZoneNames::GRAVE)) {
        return QStringLiteral("Graveyard");
    }
    if (zone == QLatin1String(ZoneNames::EXILE)) {
        return QStringLiteral("Exile");
    }
    if (zone == QLatin1String(ZoneNames::HAND)) {
        return QStringLiteral("Hand");
    }
    if (zone == QLatin1String(ZoneNames::DECK)) {
        return QStringLiteral("Library");
    }
    if (zone == QLatin1String(ZoneNames::STACK)) {
        return QStringLiteral("Stack");
    }
    if (zone == QLatin1String(ZoneNames::TABLE)) {
        return QStringLiteral("Battlefield");
    }
    return {};
}

/// A face-up permanent with a replacement effect the server can't apply, for any of the event kinds
/// in @p events (rules::ReplacementSpec::EventKind bits). Lines that only concern their own card
/// (`Card.Self`) count only when that card is @p affected. Moved lines count only when @p origin and
/// @p destination (Forge zone names, empty = any) match their Origin$ / Destination$. Inert lines never block.
const Server_Card *blockingReplacer(const rules::CardScriptLibrary &library,
                                    const QList<Server_Player *> &players,
                                    int events,
                                    const Server_Card *affected = nullptr,
                                    const QString &origin = {},
                                    const QString &destination = {})
{
    for (Server_Player *p : players) {
        Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
        for (const Server_Card *permanent : table ? table->getCards() : QList<Server_Card *>()) {
            const rules::CardFace *face = permanent->getFaceDown() ? nullptr : faceOf(library, permanent);
            for (const rules::ScriptAbility &r : face ? face->replacements : QList<rules::ScriptAbility>()) {
                const rules::ReplacementSpec spec = rules::cachedReplacementSpec(*face, r);
                if (spec.kind == rules::ReplacementSpec::Unsupported && (spec.events & events) &&
                    (!spec.selfOnly || permanent == affected) && spec.matchesMove(origin, destination)) {
                    return permanent;
                }
            }
        }
    }
    return nullptr;
}

QString describeSkippedLink(const rules::ScriptAbility &link, const QStringList &reasons)
{
    const QString api = link.api.isEmpty() ? QStringLiteral("effect") : link.api;
    if (reasons.size() == 1 && reasons.first() == QStringLiteral("api:") + api) {
        return api;
    }
    return QStringLiteral("%1 (%2)").arg(api, reasons.join(QStringLiteral(", ")));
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
                                    ResolveRecord *recordOut,
                                    QString *warningOut,
                                    PromptCursor *cursor,
                                    const QString &faceName)
{
    if (warningOut) {
        warningOut->clear();
    }
    if (card->getFaceDown()) {
        return QStringLiteral("face-down spells are resolved by hand");
    }
    const FaceChoice choice = chooseFace(library, card, faceName);
    if (!choice.script) {
        return QStringLiteral("no card script for this card");
    }
    if (!choice) {
        return QStringLiteral("split card: resolve the half you cast by hand");
    }
    const rules::CardFace &face = choice.script->faces[choice.face];
    const rules::FaceSupport support = rules::checkSupport(face);

    rules::ScriptAbility firstLink;
    QStringList fullReasons;
    Server_Card *sourcePermanent = nullptr; // the card an offered trigger came from, if it is still around
    if (card->isOfferedTrigger()) {
        if (support.vetoed) {
            return QStringLiteral("this card has effects the server does not automate (%1)")
                .arg(support.vetoReasons.join(QStringLiteral(", ")));
        }
        const int index = card->getOfferedTrigger();
        if (index >= face.triggers.size()) {
            return QStringLiteral("this trigger is no longer on the card; move it away");
        }
        const QString source = QStringLiteral("T:%1").arg(index);
        for (const rules::AbilitySupport &a : support.abilities) {
            if (a.source == source && !a.supported) {
                return QStringLiteral("not automated yet (%1)").arg(a.reasons.join(QStringLiteral(", ")));
            }
        }
        const QString execute = face.triggers[index].param(QStringLiteral("Execute")).trimmed();
        if (execute.isEmpty() || !face.svars.contains(execute)) {
            return QStringLiteral("this trigger's effect (%1) is missing from the card").arg(execute);
        }
        firstLink = rules::ScriptAbility::parse(face.svars.value(execute));
        sourcePermanent = card->getOfferedTriggerSource();
    } else {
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
            if (support.vetoed) {
                return QStringLiteral("this card has effects the server does not automate (%1)")
                    .arg(support.vetoReasons.join(QStringLiteral(", ")));
            }
            return QStringLiteral("not a spell with an effect to resolve");
        }
        const QString source = QStringLiteral("A:%1").arg(spell);
        for (const rules::AbilitySupport &a : support.abilities) {
            if (a.source == source) {
                fullReasons = a.reasons;
                break;
            }
        }
        firstLink = face.abilities[spell];
    }

    // Plan every step before changing anything. Links that are not automated yet are skipped and
    // reported as a partial-resolve warning as long as at least one non-Cleanup link can run.
    const QList<Server_Player *> players = livePlayers(game);
    Server_Player *chosenPlayer = nullptr;
    auto definedPlayers = [&](const QString &defined) {
        QList<Server_Player *> result;
        if (defined == QLatin1String("ChosenPlayer")) {
            if (chosenPlayer) {
                result.append(chosenPlayer);
            }
            return result;
        }
        for (Server_Player *p : players) {
            const bool you = p == caster;
            if (defined == QLatin1String("Player") || (defined == QLatin1String("You") && you) ||
                (defined != QLatin1String("You") && defined != QLatin1String("Player") && !you)) {
                result.append(p);
            }
        }
        return result;
    };

    QStringList skippedWarnings;
    if (support.vetoed) {
        skippedWarnings.append(support.vetoReasons);
    }

    // Expand the ability into the links that will run, asking the caster every choice on the way:
    // optional links (yes/no), Charm modes (their SVar chains are spliced in) and ChoosePlayer.
    // Answers come from the cursor; a missing one stops here, before anything has changed.
    PromptCursor noPrompts;
    PromptCursor &prompts = cursor ? *cursor : noPrompts;
    QList<rules::ScriptAbility> chain;
    bool halted = false;
    bool playerWasChosen = false;
    bool choiceResolvedToNoOp = false;
    auto ask = [&](const PromptSpec &spec, QStringList &keys) {
        if (prompts.ask(spec, keys)) {
            return true;
        }
        halted = true;
        if (!cursor && prompts.refusal.isEmpty()) {
            prompts.refusal = QStringLiteral("this spell needs a choice, which this command can't ask");
        }
        return false;
    };
    auto expand = [&](auto &&self, const rules::ScriptAbility &link, int depth) -> void {
        if (halted) {
            return;
        }
        if (depth > 16) {
            skippedWarnings.append(QStringLiteral("remaining chained effects (chain too deep)"));
            return;
        }
        if (!link.isValid()) {
            halted = true;
            prompts.refusal = QStringLiteral("this spell's effect chain can't be read; resolve it by hand");
            return;
        }
        QStringList keys;
        const QStringList linkCheck = rules::checkAbilityLink(link, playerWasChosen);
        if (link.api == QLatin1String("Charm") && linkCheck.isEmpty()) {
            const QStringList modes = link.param(QStringLiteral("Choices")).split(',', Qt::SkipEmptyParts);
            const int most = link.param(QStringLiteral("CharmNum"), QStringLiteral("1")).toInt();
            const int least = link.param(QStringLiteral("MinCharmNum"), QString::number(most)).toInt();
            PromptSpec spec;
            spec.kind = PromptSpec::PickMode;
            spec.text = QStringLiteral("Choose %1").arg(most == 1 ? QStringLiteral("a mode") : QStringLiteral("modes"));
            for (const QString &mode : modes) {
                const QString key = mode.trimmed();
                const rules::ScriptAbility modeLink = rules::ScriptAbility::parse(face.svars.value(key));
                spec.options.append({key, modeLink.param(QStringLiteral("SpellDescription"), key)});
            }
            bool readable = !modes.isEmpty();
            for (const PromptOption &o : spec.options) {
                readable = readable && rules::ScriptAbility::parse(face.svars.value(o.key)).isValid();
            }
            if (!readable) {
                halted = true;
                prompts.refusal = QStringLiteral("this spell's modes can't be read; resolve it by hand");
                return;
            }
            spec.max = qMin(most, int(spec.options.size()));
            spec.min = qMin(least, spec.max);
            if (!ask(spec, keys)) {
                return;
            }
            if (keys.isEmpty()) {
                choiceResolvedToNoOp = true;
            }
            for (const PromptOption &o : spec.options) {
                if (keys.contains(o.key)) {
                    self(self, rules::ScriptAbility::parse(face.svars.value(o.key)), depth + 1);
                }
            }
        } else if (link.api == QLatin1String("ChoosePlayer") && linkCheck.isEmpty()) {
            PromptSpec spec;
            spec.kind = PromptSpec::PickPlayer;
            spec.text = link.param(QStringLiteral("ChoiceTitle"), QStringLiteral("Choose a player"));
            const bool opponentsOnly = link.param(QStringLiteral("Choices")).trimmed() == QLatin1String("Player.Opponent");
            for (Server_Player *p : players) {
                if (!opponentsOnly || p != caster) {
                    spec.options.append({QStringLiteral("p%1").arg(p->getPlayerId()),
                                         QString::fromStdString(p->getUserInfo()->name()), p->getPlayerId()});
                }
            }
            if (spec.options.isEmpty()) {
                halted = true;
                prompts.refusal = QStringLiteral("there is no player to choose");
                return;
            }
            if (!ask(spec, keys)) {
                return;
            }
            chosenPlayer = findLivePlayer(game, keys.first().mid(1).toInt());
            playerWasChosen = true;
        } else {
            bool run = true;
            if (linkCheck.isEmpty() && link.param(QStringLiteral("Optional")).trimmed() == QLatin1String("True")) {
                PromptSpec spec;
                spec.kind = PromptSpec::Confirm;
                spec.text = QStringLiteral("Do you want to %1?")
                                .arg(link.param(QStringLiteral("SpellDescription"), link.api));
                spec.options = {{QStringLiteral("yes"), QStringLiteral("Yes")}, {QStringLiteral("no"), QStringLiteral("No")}};
                if (!ask(spec, keys)) {
                    return;
                }
                run = keys.first() == QLatin1String("yes");
                if (!run) {
                    choiceResolvedToNoOp = true;
                }
            }
            if (run) {
                chain.append(link);
            }
        }
        const QString sub = link.param(QStringLiteral("SubAbility"));
        if (!sub.isEmpty() && !halted) {
            if (!face.svars.contains(sub)) {
                skippedWarnings.append(QStringLiteral("missing SubAbility %1").arg(sub));
                return;
            }
            const rules::ScriptAbility next = rules::ScriptAbility::parse(face.svars.value(sub));
            if (!next.isValid()) {
                skippedWarnings.append(QStringLiteral("unparsed SubAbility %1").arg(sub));
                return;
            }
            self(self, next, depth + 1);
        }
    };
    expand(expand, firstLink, 0);
    if (halted) {
        return prompts.refusal; // empty when cursor->needed holds the question to ask
    }

    // Partition chain into links the server can automate vs. links to finish by hand.
    QList<rules::ScriptAbility> supportedLinks;
    int supportedTargetedLinks = 0;
    for (const rules::ScriptAbility &link : chain) {
        const QStringList linkReasons = rules::checkAbilityLink(link, playerWasChosen);
        if (!linkReasons.isEmpty()) {
            skippedWarnings.append(describeSkippedLink(link, linkReasons));
            continue;
        }
        if (link.has(QStringLiteral("ValidTgts"))) {
            ++supportedTargetedLinks;
        }
        supportedLinks.append(link);
    }
    if (supportedTargetedLinks > 1) {
        return QStringLiteral("only one effect of a spell can have a target; resolve it by hand");
    }

    // Targets come from the caster's arrows for the one supported targeted link.
    // Arrows are deleted as soon as their cards move, so the target is read once, here.
    Target target;
    for (const rules::ScriptAbility &link : supportedLinks) {
        if (link.has(QStringLiteral("ValidTgts"))) {
            const QString reason = findTarget(library, caster, card, sourcePermanent, link, target);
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
        if (const Server_Card *replacer =
                blockingReplacer(library, players, rules::ReplacementSpec::MoveEvent, permanent,
                                 QStringLiteral("Battlefield"), forgeZone(step.destination))) {
            return QStringLiteral("%1 changes where cards go; resolve it by hand").arg(nameOf(replacer));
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
        if (const Server_Card *replacer = blockingReplacer(library, players, rules::ReplacementSpec::DamageEvent)) {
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
    int tokensPlanned = 0;
    int supportedEffects = 0;
    bool spellPlaced = false; // a handler moves the spell itself (EffectPlan::placesSpell)
    QString firstUnmodelledReason;
    // Picks are asked against the board as it is before any link runs, so a pick that follows a link that changed
    // that hand or battlefield can't be asked (checkSupport reports it as prompt:after-<api>).
    QString handChangedBy;
    QString boardChangedBy;
    EffectPlanContext handlerContext;
    handlerContext.game = game;
    handlerContext.caster = caster;
    handlerContext.library = &library;
    handlerContext.spell = card;
    handlerContext.sourcePermanent = sourcePermanent;
    handlerContext.players = players;
    handlerContext.definedPlayers = definedPlayers;
    handlerContext.targetPlayer = target.player;
    handlerContext.targetCard = target.card;
    handlerContext.targetController = target.controller;
    for (const rules::ScriptAbility &link : supportedLinks) {
        const QString api = link.api;
        const rules::EffectCheck *registeredCheck = rules::EffectRegistry::instance().find(api);
        const QString defined = link.param(QStringLiteral("Defined"), QStringLiteral("You")).trimmed();
        const bool targeted = link.has(QStringLiteral("ValidTgts"));
        auto blocked = [&](int events) -> QString {
            const Server_Card *replacer = blockingReplacer(library, players, events);
            return replacer ? QStringLiteral("%1 changes how this happens; resolve it by hand").arg(nameOf(replacer))
                            : QString();
        };
        if ((api == QLatin1String("Discard") && !handChangedBy.isEmpty()) ||
            (api == QLatin1String("Sacrifice") && !boardChangedBy.isEmpty())) {
            return QStringLiteral("%1 depends on what %2 did first (prompt:after-%2); resolve it by hand")
                .arg(api, api == QLatin1String("Discard") ? handChangedBy : boardChangedBy);
        }
        if ((api == QLatin1String("Draw") || api == QLatin1String("ChangeZone") || api == QLatin1String("Discard") ||
             (registeredCheck && registeredCheck->changesHand)) &&
            handChangedBy.isEmpty()) {
            handChangedBy = api.toLower();
        }
        if ((api == QLatin1String("ChangeZone") || api == QLatin1String("Destroy") ||
             api == QLatin1String("DestroyAll") || api == QLatin1String("Token") || api == QLatin1String("DealDamage") ||
             api == QLatin1String("DamageAll") || api == QLatin1String("Sacrifice") ||
             (registeredCheck && registeredCheck->changesBoard)) &&
            boardChangedBy.isEmpty()) {
            boardChangedBy = api.toLower();
        }
        // Registered families (effect_handler.h) first; the built-in effects below are the fallback.
        if (const EffectHandler *handler = EffectHandlerRegistry::instance().find(api)) {
            handlerContext.targeted = targeted;
            EffectPlan plan;
            if (const QString reason = handler->plan(link, handlerContext, plan); !reason.isEmpty()) {
                return reason;
            }
            for (const std::shared_ptr<PlannedEffect> &effect : plan.effects) {
                Step step{Step::Handler, {}, 0};
                step.effect = effect;
                steps.append(step);
            }
            if (plan.counts) {
                ++supportedEffects;
            }
            if (plan.placesSpell) {
                spellPlaced = true;
            }
            continue;
        }
        if (api == QLatin1String("Draw") && !targeted) {
            if (const QString reason = blocked(rules::ReplacementSpec::DrawEvent); !reason.isEmpty()) {
                return reason;
            }
            steps.append({Step::Draw, definedPlayers(defined), link.param(QStringLiteral("NumCards"), "1").toInt()});
            ++supportedEffects;
        } else if (api == QLatin1String("Mill")) {
            if (targeted && !target.player) {
                return QStringLiteral("this spell targets a player, not a card");
            }
            bool ok = false;
            const int amount = link.param(QStringLiteral("NumCards")).toInt(&ok);
            if (!ok || amount < 0) {
                return QStringLiteral("this spell has no mill amount the server can read");
            }
            steps.append({Step::Mill, targeted ? QList<Server_Player *>{target.player} : definedPlayers(defined), amount});
            ++supportedEffects;
        } else if (api == QLatin1String("BecomeMonarch") || api == QLatin1String("TakeInitiative")) {
            if (!game->getCommanderRules()) {
                return QStringLiteral("%1 needs Commander rules, which this game does not use").arg(api);
            }
            const QList<Server_Player *> holders = definedPlayers(defined);
            if (holders.size() != 1) {
                return QStringLiteral("%1 must name exactly one player; resolve it by hand").arg(api);
            }
            Step step{Step::Designation, holders, 0};
            step.designation = api == QLatin1String("BecomeMonarch") ? int(Command_SetDesignation::MONARCH)
                                                                      : int(Command_SetDesignation::INITIATIVE);
            steps.append(step);
            ++supportedEffects;
        } else if (api == QLatin1String("GainLife") || api == QLatin1String("LoseLife")) {
            if (targeted && !target.player) {
                return QStringLiteral("this spell targets a player, not a card");
            }
            const QList<Server_Player *> affected = targeted ? QList<Server_Player *>{target.player}
                                                             : definedPlayers(defined);
            if (const QString reason = blocked(api == QLatin1String("GainLife") ? rules::ReplacementSpec::LifeGainEvent
                                                                                 : rules::ReplacementSpec::LifeLossEvent);
                !reason.isEmpty()) {
                return reason;
            }
            const int amount = link.param(QStringLiteral("LifeAmount"), "1").toInt();
            for (const Server_Player *p : affected) {
                if (!p->hasLifeCounter()) {
                    return QStringLiteral("%1 has no life counter").arg(QString::fromStdString(p->getUserInfo()->name()));
                }
            }
            steps.append({Step::Life, affected, api == QLatin1String("GainLife") ? amount : -amount});
            ++supportedEffects;
        } else if (api == QLatin1String("DestroyAll") && !targeted) {
            const QString valid = link.param(QStringLiteral("ValidCards"));
            const rules::ValidSelector selector = rules::ValidSelector::parse(valid);
            Step step{Step::LeaveBattlefield, {}, 0};
            for (Server_Player *p : players) {
                Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
                for (Server_Card *permanent : table ? table->getCards() : QList<Server_Card *>()) {
                    const rules::Match m = selector.matches(
                        factsOf(library, permanent, p == caster, sourcePermanent && permanent == sourcePermanent));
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
            ++supportedEffects;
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
                ++supportedEffects;
                continue; // the spell still resolves; the target survives
            }
            const QString reason = leave(target.card, target.controller, step);
            if (!reason.isEmpty()) {
                return reason;
            }
            steps.append(step);
            ++supportedEffects;
        } else if (api == QLatin1String("Counter") && targeted) {
            if (!target.card) {
                return QStringLiteral("this spell targets a spell, not a player");
            }
            const QString destination = link.has(QStringLiteral("Destination"))
                                            ? link.param(QStringLiteral("Destination")).trimmed()
                                            : QStringLiteral("Graveyard");
            Step step{Step::Counter, {}, 0};
            step.destination = zoneFor(destination);
            if (step.destination.isEmpty()) {
                return QStringLiteral("Counter to %1 is not resolved by the server yet").arg(destination);
            }
            step.x = link.param(QStringLiteral("LibraryPosition")).trimmed() == QLatin1String("-1") ? -1 : 0;
            // A spell cast from another player's zone goes to its owner's zone, which is not automated.
            Server_Player *owner = nullptr;
            const QString reason = findOwner(game, target.card, target.controller, owner);
            if (!reason.isEmpty()) {
                return reason;
            }
            if (owner != target.controller) {
                return QStringLiteral("%1 is owned by another player; resolve it by hand").arg(nameOf(target.card));
            }
            // TODO(replacement-effects S2): run the destination through the ReplacementLayer once it merges, so
            // Rest in Peace exiles a countered spell and commander redirects are offered.
            step.card = target.card;
            step.controller = target.controller;
            steps.append(step);
            ++supportedEffects;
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
                            const rules::Match m = selector.matches(factsOf(
                                library, permanent, p == caster, sourcePermanent && permanent == sourcePermanent));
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
            ++supportedEffects;
        } else if (api == QLatin1String("PutCounter") || api == QLatin1String("RemoveCounter") ||
                   api == QLatin1String("PutCounterAll")) {
            const QString type = link.param(QStringLiteral("CounterType")).trimmed();
            bool ok = false;
            const int count = link.param(QStringLiteral("CounterNum"), QStringLiteral("1")).toInt(&ok);
            if (!ok || count <= 0) {
                return QStringLiteral("this effect has no counter amount the server can read");
            }
            const int signedCount = api == QLatin1String("RemoveCounter") ? -count : count;
            auto addCounters = [&](Server_Card *permanent, Server_Player *battlefield) {
                if (leaving.contains(permanent)) {
                    return QStringLiteral("%1 would get counters after leaving the battlefield; resolve it by hand")
                        .arg(nameOf(permanent));
                }
                if (permanent->counterIdForType(type) < 0) {
                    return QStringLiteral("%1 can't hold another kind of counter (%2); resolve it by hand")
                        .arg(nameOf(permanent), type);
                }
                Step step{Step::NamedCounter, {}, signedCount};
                step.card = permanent;
                step.controller = battlefield;
                step.counterType = type;
                steps.append(step);
                return QString();
            };
            QString reason;
            if (api == QLatin1String("PutCounterAll")) {
                const QString valid = link.param(QStringLiteral("ValidCards"));
                const rules::ValidSelector selector = rules::ValidSelector::parse(valid);
                for (Server_Player *p : players) {
                    Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
                    for (Server_Card *permanent : table ? table->getCards() : QList<Server_Card *>()) {
                        const rules::Match m = selector.matches(
                            factsOf(library, permanent, p == caster, sourcePermanent && permanent == sourcePermanent));
                        if (m == rules::Match::Unknown) {
                            return QStringLiteral("can't tell whether %1 is %2; resolve it by hand")
                                .arg(nameOf(permanent), valid);
                        }
                        if (m == rules::Match::Yes) {
                            reason = addCounters(permanent, p);
                            if (!reason.isEmpty()) {
                                return reason;
                            }
                        }
                    }
                }
            } else if (targeted) {
                if (!target.card) {
                    return QStringLiteral("this spell targets a card, not a player");
                }
                reason = addCounters(target.card, target.controller);
            } else {
                // Defined$ Self: the permanent an offered trigger came from, while it is still on a battlefield.
                Server_CardZone *zone = sourcePermanent ? sourcePermanent->getZone() : nullptr;
                auto *controller = zone ? qobject_cast<Server_Player *>(zone->getPlayer()) : nullptr;
                if (!controller || zone->getName() != QLatin1String(ZoneNames::TABLE)) {
                    return QStringLiteral("%1 needs its own permanent on the battlefield; resolve it by hand").arg(api);
                }
                reason = addCounters(sourcePermanent, controller);
            }
            if (!reason.isEmpty()) {
                return reason;
            }
            ++supportedEffects;
        } else if (api == QLatin1String("Token") && !targeted) {
            const rules::TokenEffect effect = rules::TokenEffect::parse(link);
            if (!effect.unsupported.isEmpty()) {
                return QStringLiteral("Token is not resolved by the server yet (%1)")
                    .arg(effect.unsupported.join(QStringLiteral(", ")));
            }
            Step step{Step::CreateTokens, {}, 0};
            step.tapped = effect.tapped;
            for (const QString &name : effect.scripts) {
                if (!library.findToken(name)) {
                    return QStringLiteral("no token script '%1' on this server; create the tokens by hand").arg(name);
                }
                step.tokens.append({name, effect.amount});
                tokensPlanned += effect.amount;
                if (tokensPlanned > MAX_TOKENS_PER_RESOLVE) {
                    return QStringLiteral("this spell would create more than %1 tokens; create them by hand")
                        .arg(MAX_TOKENS_PER_RESOLVE);
                }
            }
            steps.append(step);
            ++supportedEffects;
        } else if ((api == QLatin1String("Discard") || api == QLatin1String("Sacrifice")) &&
                   (!targeted || target.player)) {
            // Each affected player, in seat order, picks from their own hand or battlefield. With no more
            // candidates than the amount there is nothing to choose and nothing is asked.
            const bool discard = api == QLatin1String("Discard");
            const QString validKey = discard ? QStringLiteral("DiscardValid") : QStringLiteral("SacValid");
            const QString valid = link.param(validKey).trimmed();
            const rules::ValidSelector selector =
                rules::ValidSelector::parse(valid.isEmpty() ? QStringLiteral("Card") : valid);
            const int amount = link.param(discard ? QStringLiteral("NumCards") : QStringLiteral("Amount"), "1").toInt();
            if (amount < 0) {
                return QStringLiteral("this spell has no amount the server can read");
            }
            const QList<Server_Player *> affected =
                targeted ? QList<Server_Player *>{target.player} : definedPlayers(defined);
            for (Server_Player *p : affected) {
                Server_CardZone *zone = p->getZones().value(discard ? ZoneNames::HAND : ZoneNames::TABLE);
                QList<Server_Card *> candidates;
                for (Server_Card *c : zone ? zone->getCards() : QList<Server_Card *>()) {
                    const rules::Match m =
                        valid.isEmpty() ? rules::Match::Yes
                                        : selector.matches(factsOf(library, c, p == caster,
                                                                   sourcePermanent && c == sourcePermanent));
                    if (m == rules::Match::Unknown) {
                        return QStringLiteral("can't tell whether %1 is %2; resolve it by hand")
                            .arg(discard ? QStringLiteral("a card in %1's hand").arg(p->getPlayerName()) : nameOf(c),
                                 valid);
                    }
                    if (m == rules::Match::Yes) {
                        candidates.append(c);
                    }
                }
                QList<Server_Card *> chosen = candidates;
                if (amount == 0) {
                    chosen.clear();
                } else if (candidates.size() > amount) {
                    PromptSpec spec;
                    spec.kind = PromptSpec::PickCards;
                    spec.responderId = p->getPlayerId();
                    spec.min = amount;
                    spec.max = amount;
                    spec.text = discard ? QStringLiteral("Discard %1 card(s)").arg(amount)
                                        : QStringLiteral("Sacrifice %1 permanent(s)").arg(amount);
                    for (Server_Card *c : candidates) {
                        PromptOption o;
                        o.key = QStringLiteral("c%1").arg(c->getId());
                        o.label = c->getName();
                        o.playerId = p->getPlayerId();
                        o.zoneName = discard ? ZoneNames::HAND : ZoneNames::TABLE;
                        o.cardId = c->getId();
                        spec.options.append(o);
                    }
                    QStringList keys;
                    if (!ask(spec, keys)) {
                        return prompts.refusal; // empty when cursor->needed holds the question to ask
                    }
                    chosen.clear();
                    for (const QString &key : keys) {
                        chosen.append(zone->getCard(key.mid(1).toInt()));
                    }
                }
                if (discard) {
                    if (!chosen.isEmpty()) {
                        Step step{Step::Discard, {p}, 0};
                        step.discarded = chosen;
                        steps.append(step);
                    }
                } else {
                    Step step{Step::LeaveBattlefield, {}, 0};
                    for (Server_Card *c : chosen) {
                        const QString reason = leave(c, p, step);
                        if (!reason.isEmpty()) {
                            return reason;
                        }
                    }
                    if (!step.cards.isEmpty()) {
                        steps.append(step);
                    }
                }
            }
            ++supportedEffects;
        } else if ((api == QLatin1String("Pump") && targeted) || (api == QLatin1String("PumpAll") && !targeted)) {
            EndOfTurnBuff proto;
            proto.addPower = link.param(QStringLiteral("NumAtt"), QStringLiteral("0")).trimmed().toInt();
            proto.addToughness = link.param(QStringLiteral("NumDef"), QStringLiteral("0")).trimmed().toInt();
            proto.addKeywords = rules::pumpKeywords(link.param(QStringLiteral("KW")));
            proto.sourceName = nameOf(card);
            Step step{Step::Pump, {}, 0};
            if (api == QLatin1String("Pump")) {
                if (!target.card || !target.controller) {
                    return QStringLiteral("this spell targets a player, not a card");
                }
                proto.targetPlayerId = target.controller->getPlayerId();
                proto.targetCardId = target.card->getId();
                step.buffs.append(proto);
            } else {
                const QString valid = link.param(QStringLiteral("ValidCards"));
                const rules::ValidSelector selector = rules::ValidSelector::parse(valid);
                for (Server_Player *p : players) {
                    Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
                    for (Server_Card *permanent : table ? table->getCards() : QList<Server_Card *>()) {
                        const rules::Match m = selector.matches(
                            factsOf(library, permanent, p == caster, sourcePermanent && permanent == sourcePermanent));
                        if (m == rules::Match::Unknown) {
                            return QStringLiteral("can't tell whether %1 is %2; resolve it by hand")
                                .arg(nameOf(permanent), valid);
                        }
                        if (m == rules::Match::Yes) {
                            proto.targetPlayerId = p->getPlayerId();
                            proto.targetCardId = permanent->getId();
                            step.buffs.append(proto);
                        }
                    }
                }
            }
            if (proto.addPower != 0 || proto.addToughness != 0 || !proto.addKeywords.isEmpty()) {
                steps.append(step);
                ++supportedEffects;
            }
        } else if (targeted) {
            return QStringLiteral("%1 with a target is not resolved by the server yet").arg(api);
        } else if (api != QLatin1String("Cleanup")) {
            return QStringLiteral("%1 is not resolved by the server yet").arg(api);
        }
    }

    if (supportedEffects == 0 && !choiceResolvedToNoOp) {
        if (!firstUnmodelledReason.isEmpty()) {
            return firstUnmodelledReason;
        }
        if (support.vetoed) {
            return QStringLiteral("this card has effects the server does not automate (%1)")
                .arg(support.vetoReasons.join(QStringLiteral(", ")));
        }
        return QStringLiteral("not automated yet (%1)").arg(fullReasons.join(QStringLiteral(", ")));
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

    // The spell itself goes from the stack to the graveyard (offered triggers are ability tokens, not spells).
    if (!card->isOfferedTrigger()) {
        if (const Server_Card *replacer =
                blockingReplacer(library, players, rules::ReplacementSpec::MoveEvent, card, QStringLiteral("Stack"),
                                 spellPlaced ? QStringLiteral("Battlefield") : QStringLiteral("Graveyard"))) {
            return QStringLiteral("%1 changes where cards go; resolve it by hand").arg(nameOf(replacer));
        }
    }

    ResolveRecord record;
    record.casterPlayerId = caster->getPlayerId();
    record.spellCardId = card->getId();
    record.spellName = card->getFaceDown() ? QString() : card->getName();
    record.spellWasToken = card->getDestroyOnZoneChange();
    record.spellPlaced = spellPlaced;
    record.originalStackIndex = qMax(0, stack->getCards().indexOf(card));
    record.globalStackIndex = game->globalStackIndexOf(caster->getPlayerId(), card->getId());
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
                const QString typeBefore = step.card->getCounterType(step.counterId);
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
                    undoStep.counterType = typeBefore;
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
            case Step::NamedCounter: {
                const int counterId = step.card->counterIdForType(step.counterType);
                const int before = step.card->getCounter(counterId);
                Command_SetCardCounter cmd;
                cmd.set_zone(ZoneNames::TABLE);
                cmd.set_card_id(step.card->getId());
                cmd.set_counter_type(step.counterType.toStdString());
                cmd.set_counter_value(qMax(0, before + step.amount));
                ResponseContainer rc(0);
                step.controller->cmdSetCardCounter(cmd, rc, ges);
                const int delta = step.card->getCounter(counterId) - before;
                if (delta != 0) {
                    ResolveUndoStep undoStep;
                    undoStep.kind = ResolveUndoStep::CardCounter;
                    undoStep.playerId = step.controller->getPlayerId();
                    undoStep.cardId = step.card->getId();
                    undoStep.counterId = counterId;
                    undoStep.counterType = Server_Card::normalizeCounterType(step.counterType);
                    undoStep.delta = delta;
                    record.steps.append(undoStep);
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
            case Step::Mill:
                for (Server_Player *p : step.players) {
                    Server_CardZone *deck = p->getZones().value(ZoneNames::DECK);
                    Server_CardZone *grave = p->getZones().value(ZoneNames::GRAVE);
                    if (!deck || !grave) {
                        continue;
                    }
                    const int n = qMin(step.amount, static_cast<int>(deck->getCards().size()));
                    ResolveUndoStep undoStep;
                    undoStep.kind = ResolveUndoStep::Mill;
                    undoStep.playerId = p->getPlayerId();
                    for (int i = 0; i < n; ++i) {
                        const int topId = deck->getCards().at(0)->getId();
                        CardToMove top;
                        top.set_card_id(0); // the library is addressed by position, not card id
                        if (p->moveCard(ges, deck, {&top}, grave, 0, 0) != Response::RespOk) {
                            break; // record only the cards that actually moved
                        }
                        undoStep.milledCardIds.append(topId);
                    }
                    if (!undoStep.milledCardIds.isEmpty()) {
                        record.steps.append(undoStep);
                    }
                }
                break;
            case Step::Discard: {
                Server_Player *p = step.players.first();
                Server_CardZone *hand = p->getZones().value(ZoneNames::HAND);
                Server_CardZone *grave = p->getZones().value(ZoneNames::GRAVE);
                ResolveUndoStep undoStep;
                undoStep.kind = ResolveUndoStep::Discard;
                undoStep.playerId = p->getPlayerId();
                QList<int> ids;
                for (const Server_Card *c : step.discarded) {
                    ids.append(c->getId());
                }
                moveCards(ges, p, hand, step.discarded, grave, 0);
                for (int id : ids) {
                    if (grave->getCard(id)) {
                        undoStep.discardedCardIds.append(id);
                    }
                }
                if (!undoStep.discardedCardIds.isEmpty()) {
                    record.steps.append(undoStep);
                }
                break;
            }
            case Step::Handler:
                step.effect->execute(ges, record.steps);
                break;
            case Step::Designation: {
                Server_Player *holder = step.players.first();
                const int previous = game->getDesignationHolder(step.designation);
                if (previous != holder->getPlayerId()) {
                    ResolveUndoStep undoStep;
                    undoStep.kind = ResolveUndoStep::Designation;
                    undoStep.playerId = holder->getPlayerId();
                    undoStep.designation = step.designation;
                    undoStep.previousHolder = previous;
                    game->setDesignationHolder(step.designation, holder->getPlayerId(), ges);
                    record.steps.append(undoStep);
                }
                break;
            }
            case Step::CreateTokens: {
                Server_CardZone *table = caster->getZones().value(ZoneNames::TABLE);
                ResolveUndoStep undoStep;
                undoStep.kind = ResolveUndoStep::CreateTokens;
                undoStep.playerId = caster->getPlayerId();
                for (const auto &[name, amount] : step.tokens) {
                    const rules::TokenAppearance look = rules::tokenAppearance(library.findToken(name)->faces[0]);
                    for (int i = 0; i < amount; ++i) {
                        int x = table->getFreeGridColumn(-1, look.row, look.name, false);
                        x = qMax(0, x);
                        Server_Card *token = caster->createTokenCard(table, {look.name, QString()}, x, look.row,
                                                                     look.annotation, true, ges, false, look.color,
                                                                     look.pt);
                        token->setTokenScript(name);
                        if (step.tapped) {
                            caster->setCardAttrHelper(ges, caster->getPlayerId(), ZoneNames::TABLE, token->getId(),
                                                      AttrTapped, QStringLiteral("1"));
                        }
                        undoStep.createdTokenIds.append(token->getId());
                    }
                }
                if (!undoStep.createdTokenIds.isEmpty()) {
                    record.steps.append(undoStep);
                }
                break;
            }
            case Step::Pump:
                if (!step.buffs.isEmpty()) {
                    game->addEotBuffs(step.buffs);
                    ResolveUndoStep undoStep;
                    undoStep.kind = ResolveUndoStep::EotBuff;
                    undoStep.addedBuffs = step.buffs;
                    record.steps.append(undoStep);
                }
                break;
            case Step::Counter: {
                Server_Player *holder = step.controller;
                Server_CardZone *holderStack = holder->getZones().value(ZoneNames::STACK);
                Server_CardZone *destZone = holder->getZones().value(step.destination);
                if (!holderStack || !destZone) {
                    break;
                }
                Server_Card *countered = step.card;
                ResolveUndoStep undoStep;
                undoStep.kind = ResolveUndoStep::CounterSpell;
                undoStep.playerId = holder->getPlayerId();
                undoStep.countered = snapshotCard(countered, holder->getPlayerId(), holder->getPlayerId(),
                                                  step.destination, step.x);
                undoStep.counteredStackIndex = qMax(0, int(holderStack->getCards().indexOf(countered)));
                undoStep.counteredGlobalIndex = game->globalStackIndexOf(holder->getPlayerId(), countered->getId());
                Event_GameLogNotice notice;
                notice.set_notice_type(Event_GameLogNotice::SPELL_COUNTERED);
                notice.set_card_id(countered->getId());
                notice.set_card_name(nameOf(countered).toStdString());
                notice.set_zone_name(step.destination.toStdString());
                moveCards(ges, holder, holderStack, {countered}, destZone, step.x);
                // A token or a card put into the library gets a new id; a card in a visible zone keeps its own.
                if (!undoStep.countered.wasToken && step.destination != QLatin1String(ZoneNames::DECK)) {
                    undoStep.countered.movedCardId = countered->getId();
                }
                notices.append(notice);
                record.steps.append(undoStep);
                break;
            }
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

    if (!spellPlaced) {
        CardToMove spellMove;
        spellMove.set_card_id(card->getId());
        caster->moveCard(ges, stack, {&spellMove}, caster->getZones().value(ZoneNames::GRAVE), 0, 0);
    }

    if (recordOut) {
        *recordOut = std::move(record);
    }
    if (warningOut && !skippedWarnings.isEmpty()) {
        *warningOut = QStringLiteral("finish by hand: %1").arg(skippedWarnings.join(QStringLiteral("; ")));
    }
    return {};
}

/// The one link of @p face's spell ability chain that has a target, for the valid-target query.
/// Returns false with @p status and @p reason set when there is none or it can't be told.
static bool targetedLink(const rules::CardFace &face,
                         rules::ScriptAbility &link,
                         Response_ValidTargets::Status &status,
                         QString &reason)
{
    int spell = -1;
    for (int i = 0; i < face.abilities.size(); ++i) {
        if (face.abilities[i].kind == QLatin1String("SP")) {
            if (spell != -1) {
                status = Response_ValidTargets::UNSUPPORTED;
                reason = QStringLiteral("this spell has several modes");
                return false;
            }
            spell = i;
        }
    }
    status = Response_ValidTargets::NO_TARGETS;
    if (spell == -1) {
        reason = QStringLiteral("not a spell with an effect");
        return false;
    }
    int found = 0;
    int length = 0;
    for (rules::ScriptAbility step = face.abilities[spell]; step.isValid() && length < 16; ++length) {
        if (step.has(QStringLiteral("ValidTgts")) && ++found == 1) {
            link = step;
        }
        const QString sub = step.param(QStringLiteral("SubAbility"));
        if (sub.isEmpty()) {
            break;
        }
        step = rules::ScriptAbility::parse(face.svars.value(sub));
    }
    if (found == 0) {
        reason = QStringLiteral("this spell has no target");
        return false;
    }
    if (found > 1) {
        status = Response_ValidTargets::UNSUPPORTED;
        reason = QStringLiteral("only one effect of a spell can have a target");
        return false;
    }
    return true;
}

void CardEffectResolver::validTargets(const Server_Card *spell, Response_ValidTargets &out) const
{
    auto refuse = [&out](Response_ValidTargets::Status status, const QString &reason) {
        out.set_status(status);
        out.set_reason(reason.toStdString());
    };
    if (spell->getFaceDown()) {
        refuse(Response_ValidTargets::UNSUPPORTED, QStringLiteral("face-down spells are resolved by hand"));
        return;
    }
    const auto lookup = library.find(spell->getName());
    if (!lookup) {
        refuse(Response_ValidTargets::NO_SCRIPT, QStringLiteral("no card script for this card"));
        return;
    }
    if (lookup.face < 0) {
        refuse(Response_ValidTargets::UNSUPPORTED, QStringLiteral("split card: resolve the half you cast by hand"));
        return;
    }
    rules::ScriptAbility link;
    Response_ValidTargets::Status status = Response_ValidTargets::OK;
    QString reason;
    if (!targetedLink(lookup.script->faces[lookup.face], link, status, reason)) {
        refuse(status, reason);
        return;
    }
    const QString valid = link.param(QStringLiteral("ValidTgts")).trimmed();
    const rules::TargetSpec spec = rules::TargetSpec::parse(valid);
    if (!spec.isSupported()) {
        refuse(Response_ValidTargets::UNSUPPORTED,
               QStringLiteral("the target %1 is not understood yet").arg(spec.unsupported.join(QStringLiteral(", "))));
        return;
    }

    if (link.api == QLatin1String("Counter")) {
        if (link.param(QStringLiteral("TargetType")).trimmed() != QLatin1String("Spell")) {
            refuse(Response_ValidTargets::UNSUPPORTED,
                   QStringLiteral("countering abilities is resolved by hand"));
            return;
        }
        // A counterspell targets spells on any player's stack, never a permanent or a player.
        out.set_status(Response_ValidTargets::OK);
        for (Server_Player *player : livePlayers(game)) {
            Server_CardZone *stack = spec.hasCards ? player->getZones().value(ZoneNames::STACK) : nullptr;
            for (const Server_Card *card : stack ? stack->getCards() : QList<Server_Card *>()) {
                Server_Player *controller = nullptr;
                QString ignored;
                const Legality legality =
                    stackTargetLegality(library, caster, spec, valid, card, spell, controller, ignored);
                if (legality == Legality::Illegal) {
                    continue;
                }
                Response_ValidTargets::CardRef *ref =
                    legality == Legality::Legal ? out.add_legal_cards() : out.add_unknown_cards();
                ref->set_player_id(player->getPlayerId());
                ref->set_card_id(card->getId());
                ref->set_zone(ZoneNames::STACK);
            }
        }
        return;
    }

    out.set_status(Response_ValidTargets::OK);
    for (Server_Player *player : livePlayers(game)) {
        QString ignored;
        if (spec.players != rules::TargetSpec::None &&
            playerTargetLegality(spec, valid, caster, player, ignored) == Legality::Legal) {
            out.add_legal_player_ids(player->getPlayerId());
        }
        Server_CardZone *table = player->getZones().value(ZoneNames::TABLE);
        for (const Server_Card *card : spec.hasCards && table ? table->getCards() : QList<Server_Card *>()) {
            Server_Player *controller = nullptr;
            const Legality legality = cardTargetLegality(library, caster, spec, valid, card, controller, ignored);
            if (legality == Legality::Illegal) {
                continue;
            }
            Response_ValidTargets::CardRef *ref =
                legality == Legality::Legal ? out.add_legal_cards() : out.add_unknown_cards();
            ref->set_player_id(player->getPlayerId());
            ref->set_card_id(card->getId());
        }
    }
}

QString CardEffectResolver::checkCounterStep(Server_Game *game, const ResolveUndoStep &step)
{
    Server_Player *p = findLivePlayer(game, step.playerId);
    if (!p) {
        return QStringLiteral("an affected player is no longer in the game");
    }
    if (!p->getCounters().contains(step.counterId)) {
        return QStringLiteral("a counter of %1 is gone").arg(p->getPlayerName());
    }
    return {};
}

void CardEffectResolver::undoCounterStep(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges)
{
    if (Server_Player *p = findLivePlayer(game, step.playerId)) {
        p->changeCounter(step.counterId, -step.delta, ges);
    }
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
    if (!record.noSpell && !record.spellPlaced && !record.spellWasToken && !casterGrave->getCard(record.spellCardId)) {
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
            case ResolveUndoStep::Discard: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                if (!p) {
                    return QStringLiteral("an affected player is no longer in the game");
                }
                Server_CardZone *grave = p->getZones().value(ZoneNames::GRAVE);
                if (!grave || !p->getZones().value(ZoneNames::HAND)) {
                    return QStringLiteral("%1's zones are unavailable").arg(p->getPlayerName());
                }
                for (int cardId : step.discardedCardIds) {
                    if (!grave->getCard(cardId)) {
                        return QStringLiteral("a card discarded by %1 is no longer in their graveyard")
                            .arg(p->getPlayerName());
                    }
                }
                break;
            }
            case ResolveUndoStep::EotBuff:
                break; // buffs that already expired or whose card left are simply not there to remove
            case ResolveUndoStep::Counter: {
                const QString problem = checkCounterStep(game, step);
                if (!problem.isEmpty()) {
                    return problem;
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
            case ResolveUndoStep::Mill: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                if (!p) {
                    return QStringLiteral("an affected player is no longer in the game");
                }
                Server_CardZone *grave = p->getZones().value(ZoneNames::GRAVE);
                if (!grave || !p->getZones().value(ZoneNames::DECK)) {
                    return QStringLiteral("%1's zones are unavailable").arg(p->getPlayerName());
                }
                for (int cardId : step.milledCardIds) {
                    if (!grave->getCard(cardId)) {
                        return QStringLiteral("a card milled from %1's library is no longer in their graveyard")
                            .arg(p->getPlayerName());
                    }
                }
                break;
            }
            case ResolveUndoStep::Damage:
                break; // damage that is gone (turn change, card moved by hand) is skipped, not a refusal
            case ResolveUndoStep::CardCounter: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
                if (!table || !table->getCard(step.cardId)) {
                    return QStringLiteral("a permanent whose counters changed is no longer on the battlefield");
                }
                break;
            }
            case ResolveUndoStep::CreateTokens: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
                if (!table) {
                    return QStringLiteral("an affected player is no longer in the game");
                }
                for (int cardId : step.createdTokenIds) {
                    if (!table->getCard(cardId)) {
                        return QStringLiteral("a token created by %1 has moved or is gone")
                            .arg(record.spellName.isEmpty() ? QStringLiteral("the resolved spell") : record.spellName);
                    }
                }
                break;
            }
            case ResolveUndoStep::Handler: {
                const EffectHandler *handler = EffectHandlerRegistry::instance().findFamily(step.handler);
                if (!handler) {
                    return QStringLiteral("this resolve used an effect (%1) the server no longer has").arg(step.handler);
                }
                if (const QString reason = handler->checkUndo(game, step); !reason.isEmpty()) {
                    return reason;
                }
                break;
            }
            case ResolveUndoStep::Designation: {
                if (game->getDesignationHolder(step.designation) != step.playerId) {
                    return QStringLiteral("the monarch or initiative has changed hands since the resolve");
                }
                if (step.previousHolder != -1 && !findLivePlayer(game, step.previousHolder)) {
                    return QStringLiteral("the previous holder is no longer in the game");
                }
                break;
            }
            case ResolveUndoStep::CounterSpell: {
                const ResolveSnapshotCard &snap = step.countered;
                Server_Player *holder = findLivePlayer(game, snap.playerId);
                if (!holder) {
                    return QStringLiteral("the player whose spell was countered is no longer in the game");
                }
                Server_CardZone *destZone = holder->getZones().value(snap.destinationZone);
                if (!destZone || !holder->getZones().value(ZoneNames::STACK)) {
                    return QStringLiteral("%1's zones are unavailable").arg(holder->getPlayerName());
                }
                if (!snap.wasToken) {
                    if (snap.destinationZone == QLatin1String(ZoneNames::DECK)) {
                        const QList<Server_Card *> &deckCards = destZone->getCards();
                        const int idx = snap.destinationX == -1 ? deckCards.size() - 1 : 0;
                        if (deckCards.isEmpty() || idx < 0 || deckCards.at(idx)->getName() != snap.name) {
                            return QStringLiteral("%1 is no longer at its expected position in %2's library")
                                .arg(snap.name, holder->getPlayerName());
                        }
                    } else if (!destZone->getCard(snap.movedCardId)) {
                        return QStringLiteral("%1 is no longer in %2's %3")
                            .arg(snap.name, holder->getPlayerName(), snap.destinationZone);
                    }
                }
                break;
            }
            case ResolveUndoStep::LeaveBattlefield: {
                const QString problem = creaturedamage::checkLeaveStep(game, step);
                if (!problem.isEmpty()) {
                    return problem;
                }
                break;
            }
        }
    }

    // Phase 2: apply exact inverse operations in reverse order.
    if (record.noSpell) {
        // a state-based action: no spell to put back
    } else if (record.spellPlaced) {
        // The handler that placed the spell brings it back to the stack when its own step is undone.
    } else if (record.spellWasToken) {
        Server_Card *restoredSpell = recreateToken(caster, ZoneNames::STACK, record.spellSnapshot, ges);
        restoreCardState(caster, ZoneNames::STACK, restoredSpell, record.spellSnapshot, ges);
        if (restoredSpell != nullptr) {
            game->setStackSlot(caster->getPlayerId(), restoredSpell->getId(), record.globalStackIndex);
        }
    } else {
        CardToMove spellReturn;
        spellReturn.set_card_id(record.spellCardId);
        spellReturn.set_face_down(record.spellSnapshot.faceDown);
        const int stackPos = qMin(record.originalStackIndex, casterStack->getCards().size());
        caster->moveCard(ges, casterGrave, {&spellReturn}, casterStack, stackPos, 0, false);
        restoreCardState(caster, ZoneNames::STACK, casterStack->getCard(record.spellCardId), record.spellSnapshot, ges);
        game->setStackSlot(caster->getPlayerId(), record.spellCardId, record.globalStackIndex);
    }

    for (int i = record.steps.size() - 1; i >= 0; --i) {
        const ResolveUndoStep &step = record.steps.at(i);
        switch (step.kind) {
            case ResolveUndoStep::LeaveBattlefield:
                creaturedamage::undoLeaveStep(game, step, ges);
                break;
            case ResolveUndoStep::CounterSpell: {
                const ResolveSnapshotCard &snap = step.countered;
                Server_Player *holder = findLivePlayer(game, snap.playerId);
                Server_CardZone *destZone = holder->getZones().value(snap.destinationZone);
                Server_CardZone *holderStack = holder->getZones().value(ZoneNames::STACK);
                Server_Card *restored = nullptr;
                if (snap.wasToken) {
                    restored = recreateToken(holder, ZoneNames::STACK, snap, ges);
                } else {
                    QSet<int> beforeIds;
                    for (const Server_Card *c : holderStack->getCards()) {
                        beforeIds.insert(c->getId());
                    }
                    CardToMove ret;
                    if (snap.destinationZone == QLatin1String(ZoneNames::DECK)) {
                        ret.set_card_id(snap.destinationX == -1 ? destZone->getCards().size() - 1 : 0);
                    } else {
                        ret.set_card_id(snap.movedCardId);
                    }
                    ret.set_face_down(snap.faceDown);
                    holder->moveCard(ges, destZone, {&ret},  holderStack,
                                     qMin(step.counteredStackIndex, int(holderStack->getCards().size())), 0, false);
                    for (Server_Card *c : holderStack->getCards()) {
                        if (!beforeIds.contains(c->getId())) {
                            restored = c;
                            break;
                        }
                    }
                }
                if (restored) {
                    restoreCardState(holder, ZoneNames::STACK, restored, snap, ges);
                    game->setStackSlot(holder->getPlayerId(), restored->getId(), step.counteredGlobalIndex);
                }
                break;
            }
            case ResolveUndoStep::CreateTokens: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
                for (int k = step.createdTokenIds.size() - 1; k >= 0; --k) {
                    if (Server_Card *token = table->getCard(step.createdTokenIds.at(k))) {
                        // The token is destroyed on leaving the battlefield.
                        moveCards(ges, p, table, {token}, p->getZones().value(ZoneNames::GRAVE), 0);
                    }
                }
                break;
            }
            case ResolveUndoStep::Discard: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                Server_CardZone *hand = p->getZones().value(ZoneNames::HAND);
                Server_CardZone *grave = p->getZones().value(ZoneNames::GRAVE);
                for (int k = step.discardedCardIds.size() - 1; k >= 0; --k) {
                    CardToMove ret;
                    ret.set_card_id(step.discardedCardIds.at(k));
                    p->moveCard(ges, grave, {&ret}, hand, -1, 0, false);
                }
                break;
            }
            case ResolveUndoStep::EotBuff:
                game->removeEotBuffs(step.addedBuffs);
                break;
            case ResolveUndoStep::Life: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                p->changeLife(-step.lifeDelta, ges);
                break;
            }
            case ResolveUndoStep::Mill: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                Server_CardZone *grave = p->getZones().value(ZoneNames::GRAVE);
                Server_CardZone *deck = p->getZones().value(ZoneNames::DECK);
                // Last milled goes back first, so the first milled card ends up on top again.
                for (int k = step.milledCardIds.size() - 1; k >= 0; --k) {
                    CardToMove ret;
                    ret.set_card_id(step.milledCardIds.at(k));
                    p->moveCard(ges, grave, {&ret}, deck, 0, 0, false);
                }
                break;
            }
            case ResolveUndoStep::Handler:
                EffectHandlerRegistry::instance().findFamily(step.handler)->undo(game, step, ges);
                break;
            case ResolveUndoStep::Counter:
                undoCounterStep(game, step, ges);
                break;
            case ResolveUndoStep::Designation:
                game->setDesignationHolder(step.designation, step.previousHolder, ges);
                break;
            case ResolveUndoStep::Damage:
                creaturedamage::undoDamageStep(game, step, ges);
                break;
            case ResolveUndoStep::CardCounter: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
                const Server_Card *c = table ? table->getCard(step.cardId) : nullptr;
                if (c) {
                    Command_SetCardCounter cmd;
                    cmd.set_zone(ZoneNames::TABLE);
                    cmd.set_card_id(step.cardId);
                    if (step.counterType.isEmpty()) {
                        cmd.set_counter_id(step.counterId);
                    } else {
                        cmd.set_counter_type(step.counterType.toStdString());
                    }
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

bool creaturedamage::toughnessOf(const rules::CardScriptLibrary &library, const Server_Card *card, int &toughness)
{
    return ::toughnessOf(library, card, toughness);
}

QList<QPair<int, int>> creaturedamage::applyLethal(Server_Game *game,
                                                   const rules::CardScriptLibrary &library,
                                                   const QList<Damaged> &damaged,
                                                   ResolveRecord &record,
                                                   GameEventStorage &ges,
                                                   int noticePlayerId)
{
    // One entry per creature, in the order they were first damaged.
    QList<Damaged> merged;
    for (const Damaged &d : damaged) {
        if (!d.card || !d.controller) {
            continue;
        }
        bool found = false;
        for (Damaged &m : merged) {
            if (m.card == d.card) {
                m.dealt += d.dealt;
                m.deathtouch |= d.deathtouch && d.dealt > 0;
                found = true;
            }
        }
        if (!found) {
            merged.append(d);
            merged.last().deathtouch = d.deathtouch && d.dealt > 0;
        }
    }

    const QList<Server_Player *> players = livePlayers(game);
    struct Flag
    {
        Server_Card *card;
        QString reason;
    };
    QList<Flag> flags;
    QMap<std::pair<Server_Player *, Server_Player *>, QList<Server_Card *>> dying;
    QSet<const Server_Card *> killed;
    QList<QPair<int, int>> died;
    for (const Damaged &m : merged) {
        int toughness = 0;
        const bool known = ::toughnessOf(library, m.card, toughness);
        const bool lethal = m.deathtouch || (known && m.card->getDamage() >= toughness);
        if (!lethal) {
            if (!known && m.dealt > 0) {
                flags.append({m.card, QStringLiteral("its toughness is not known")});
            }
            continue;
        }
        if (isIndestructible(library, m.card)) {
            flags.append({m.card, QStringLiteral("it is indestructible")});
            continue;
        }
        if (hasRegenerate(library, m.card)) {
            flags.append({m.card, QStringLiteral("it can regenerate")});
            continue;
        }
        Server_Player *owner = nullptr;
        QString reason = findOwner(game, m.card, m.controller, owner);
        if (reason.isEmpty()) {
            if (const Server_Card *replacer =
                    blockingReplacer(library, players, rules::ReplacementSpec::MoveEvent, m.card,
                                     QStringLiteral("Battlefield"), QStringLiteral("Graveyard"))) {
                reason = QStringLiteral("%1 changes where cards go; move it by hand").arg(nameOf(replacer));
            }
        }
        if (!reason.isEmpty()) {
            flags.append({m.card, reason});
            continue;
        }
        dying[{m.controller, owner}].append(m.card);
        killed.insert(m.card);
        died.append({m.controller->getPlayerId(), m.card->getId()});
    }

    QMap<const Server_Card *, int> dealt;
    for (const Damaged &m : merged) {
        dealt[m.card] = m.dealt;
        if (m.dealt > 0 && !killed.contains(m.card)) {
            ResolveUndoStep undoStep;
            undoStep.kind = ResolveUndoStep::Damage;
            undoStep.playerId = m.controller->getPlayerId();
            undoStep.cardId = m.card->getId();
            undoStep.delta = m.dealt;
            record.steps.append(undoStep);
        }
    }

    // The creatures that died leave as one step (the same move as a resolve's lethal pass).
    QSet<QPair<int, int>> leavingSet;
    for (auto it = dying.cbegin(); it != dying.cend(); ++it) {
        for (const Server_Card *permanent : it.value()) {
            leavingSet.insert({it.key().first->getPlayerId(), permanent->getId()});
        }
    }
    ResolveUndoStep undoStep;
    undoStep.kind = ResolveUndoStep::LeaveBattlefield;
    for (auto it = dying.cbegin(); it != dying.cend(); ++it) {
        Server_Player *battlefield = it.key().first;
        Server_Player *owner = it.key().second;
        const int batchStart = undoStep.leftBattlefield.size();
        for (Server_Card *permanent : it.value()) {
            undoStep.leftBattlefield.append(
                snapshotCard(permanent, battlefield->getPlayerId(), owner->getPlayerId(), ZoneNames::GRAVE, 0));
            // The damage dealt now is undone with the move; what was marked before comes back.
            undoStep.leftBattlefield.last().damage = qMax(0, permanent->getDamage() - dealt.value(permanent, 0));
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
        if (battlefield != owner) {
            moveCards(ges, battlefield, battlefield->getZones().value(ZoneNames::TABLE), it.value(),
                      owner->getZones().value(ZoneNames::TABLE), 0);
        }
        moveCards(ges, owner, owner->getZones().value(ZoneNames::TABLE), it.value(),
                  owner->getZones().value(ZoneNames::GRAVE), 0);
        for (int k = 0; k < it.value().size(); ++k) {
            ResolveSnapshotCard &snap = undoStep.leftBattlefield[batchStart + k];
            if (!snap.wasToken) {
                snap.movedCardId = it.value().at(k)->getId();
            }
        }
    }
    if (!undoStep.leftBattlefield.isEmpty()) {
        record.steps.append(undoStep);
    }

    for (const Flag &flag : flags) {
        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::LETHAL_DAMAGE);
        notice.set_card_id(flag.card->getId());
        notice.set_card_name(nameOf(flag.card).toStdString());
        notice.set_value(flag.card->getDamage());
        notice.set_reason(flag.reason.toStdString());
        ges.enqueueGameEvent(notice, noticePlayerId);
    }
    return died;
}

QList<creaturedamage::ZeroToughnessMove>
creaturedamage::moveZeroToughness(Server_Game *game,
                                  const rules::CardScriptLibrary &library,
                                  const QList<QPair<Server_Player *, Server_Card *>> &creatures,
                                  ResolveRecord &record,
                                  GameEventStorage &ges)
{
    const QList<Server_Player *> players = livePlayers(game);
    QList<ZeroToughnessMove> results;
    QMap<std::pair<Server_Player *, Server_Player *>, QList<Server_Card *>> dying;
    for (const auto &entry : creatures) {
        Server_Player *controller = entry.first;
        Server_Card *card = entry.second;
        ZeroToughnessMove move;
        move.controllerId = controller->getPlayerId();
        move.cardId = card->getId();
        move.name = nameOf(card);
        Server_Player *owner = nullptr;
        QString reason = findOwner(game, card, controller, owner);
        if (reason.isEmpty()) {
            if (const Server_Card *replacer = blockingReplacer(library, players, rules::ReplacementSpec::MoveEvent, card,
                                                               QStringLiteral("Battlefield"), QStringLiteral("Graveyard"))) {
                reason = QStringLiteral("%1 changes where cards go; move it by hand").arg(nameOf(replacer));
            }
        }
        if (reason.isEmpty()) {
            dying[{controller, owner}].append(card);
            move.moved = true;
        } else {
            move.reason = reason;
        }
        results.append(move);
    }

    QSet<QPair<int, int>> leavingSet;
    for (auto it = dying.cbegin(); it != dying.cend(); ++it) {
        for (const Server_Card *permanent : it.value()) {
            leavingSet.insert({it.key().first->getPlayerId(), permanent->getId()});
        }
    }
    ResolveUndoStep undoStep;
    undoStep.kind = ResolveUndoStep::LeaveBattlefield;
    for (auto it = dying.cbegin(); it != dying.cend(); ++it) {
        Server_Player *battlefield = it.key().first;
        Server_Player *owner = it.key().second;
        const int batchStart = undoStep.leftBattlefield.size();
        for (Server_Card *permanent : it.value()) {
            undoStep.leftBattlefield.append(
                snapshotCard(permanent, battlefield->getPlayerId(), owner->getPlayerId(), ZoneNames::GRAVE, 0));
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
        if (battlefield != owner) {
            moveCards(ges, battlefield, battlefield->getZones().value(ZoneNames::TABLE), it.value(),
                      owner->getZones().value(ZoneNames::TABLE), 0);
        }
        moveCards(ges, owner, owner->getZones().value(ZoneNames::TABLE), it.value(),
                  owner->getZones().value(ZoneNames::GRAVE), 0);
        for (int k = 0; k < it.value().size(); ++k) {
            ResolveSnapshotCard &snap = undoStep.leftBattlefield[batchStart + k];
            if (!snap.wasToken) {
                snap.movedCardId = it.value().at(k)->getId();
            }
        }
    }
    if (!undoStep.leftBattlefield.isEmpty()) {
        record.steps.append(undoStep);
    }
    return results;
}

QString creaturedamage::checkLeaveStep(Server_Game *game, const ResolveUndoStep &step)
{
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
    return {};
}

QMap<QPair<int, int>, int>
creaturedamage::undoLeaveStep(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges)
{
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
                ret.set_pt((snap.basePT.isEmpty() ? snap.pt : snap.basePT).toStdString());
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
    return restoredIds;
}

void creaturedamage::undoDamageStep(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges)
{
    Server_Player *p = findLivePlayer(game, step.playerId);
    Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
    const Server_Card *c = table ? table->getCard(step.cardId) : nullptr;
    if (c && c->getDamage() > 0) {
        p->setCardAttrHelper(ges, p->getPlayerId(), ZoneNames::TABLE, step.cardId, AttrDamage,
                             QString::number(qMax(0, c->getDamage() - step.delta)));
    }
}
