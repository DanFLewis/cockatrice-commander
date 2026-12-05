// ChangeZone: the resolve side. The support side is libcockatrice/rules/effects/zone.cpp.
//
// One targeted card moves, from one of two origins:
//  - the battlefield, to the graveyard, exile, hand or library. This is what the resolver's built-in ChangeZone
//    did before the family existed, and it records the same undo step (ResolveUndoStep::LeaveBattlefield).
//  - a graveyard, to exile, hand, library (top or bottom) or the battlefield (ZONE-S2). Graveyards are public,
//    so nothing hidden is read. The card goes to its owner's zone (a graveyard only holds its owner's cards),
//    enters the battlefield under its owner's control, and gets the same enter-state replacements a hand move
//    gets (enters tapped). A card that needs a choice or counters to enter (Auras, planeswalkers, clones) stays
//    manual, and no enter-the-battlefield trigger is offered, as for every other resolve.

#include "../effect_handler.h"
#include "../effect_support.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include "server_response_containers.h"

#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/response_valid_targets.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/replacement_spec.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/rules/target_spec.h>
#include <libcockatrice/rules/zone_move_spec.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;
using effectsupport::findOwner;
using effectsupport::forgeZone;
using effectsupport::moveCards;
using effectsupport::snapshotCard;

namespace
{

const QString kFamily = QStringLiteral("ChangeZone");

/// The zone (ZoneNames) a Forge zone moves cards to or from, or an empty string for zones not automated.
QString zoneNameFor(rules::ZoneMoveSpec::Zone zone)
{
    using Zone = rules::ZoneMoveSpec::Zone;
    switch (zone) {
        case Zone::Battlefield:
            return ZoneNames::TABLE;
        case Zone::Hand:
            return ZoneNames::HAND;
        case Zone::Graveyard:
            return ZoneNames::GRAVE;
        case Zone::Library:
            return ZoneNames::DECK;
        case Zone::Exile:
            return ZoneNames::EXILE;
        default:
            return {};
    }
}

bool hasTypeWord(const rules::CardFace *face, const QString &type)
{
    return face && face->types.split(QLatin1Char(' '), Qt::SkipEmptyParts).contains(type);
}

/// A card leaves the battlefield for the graveyard, exile, hand or library. Undone by the resolver's own
/// LeaveBattlefield undo, which restores the card's state, its attachments and its place.
class LeaveBattlefieldEffect : public PlannedEffect
{
public:
    LeaveBattlefieldEffect(Server_Card *_card, Server_Player *_battlefield, Server_Player *_owner, QString _destination, int _x)
        : card(_card), battlefield(_battlefield), owner(_owner), destination(std::move(_destination)), x(_x)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        Server_CardZone *table = battlefield->getZones().value(ZoneNames::TABLE);
        Server_CardZone *ownerTable = owner->getZones().value(ZoneNames::TABLE);
        Server_CardZone *to = owner->getZones().value(destination);
        if (!table || !ownerTable || !to || table->getCard(card->getId()) != card) {
            return;
        }
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::LeaveBattlefield;
        undoStep.leftBattlefield.append(
            snapshotCard(card, battlefield->getPlayerId(), owner->getPlayerId(), destination, x));
        undoStep.leftBattlefield.last().damage = card->getDamage();
        for (Server_Card *attached : card->getAttachedCards()) {
            if (attached->getZone() && attached->getZone()->getPlayer()) {
                undoStep.detachedAttachments.append({attached->getZone()->getPlayer()->getPlayerId(), attached->getId(),
                                                     battlefield->getPlayerId(), card->getId()});
            }
        }
        // A card can only move to another player's battlefield, so one controlled by someone else first goes back
        // to its owner's battlefield (as on concede), then to the owner's zone.
        if (battlefield != owner) {
            moveCards(ges, battlefield, table, {card}, ownerTable, 0);
        }
        moveCards(ges, owner, ownerTable, {card}, to, x);
        ResolveSnapshotCard &snap = undoStep.leftBattlefield.last();
        if (!snap.wasToken && destination != QLatin1String(ZoneNames::DECK)) {
            snap.movedCardId = card->getId();
        }
        undoSteps.append(undoStep);
    }

private:
    Server_Card *card;
    Server_Player *battlefield;
    Server_Player *owner;
    QString destination;
    int x;
};

/// A card leaves a graveyard. Undo records the destination and the card's slot in the graveyard, and is refused
/// once the card has left the destination again.
class LeaveGraveyardEffect : public PlannedEffect
{
public:
    LeaveGraveyardEffect(Server_Game *_game, Server_Card *_card, Server_Player *_owner, QString _destination, int _x)
        : game(_game), card(_card), owner(_owner), destination(std::move(_destination)), x(_x)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        Server_CardZone *grave = owner->getZones().value(ZoneNames::GRAVE);
        Server_CardZone *to = owner->getZones().value(destination);
        if (!grave || !to || grave->getCard(card->getId()) != card) {
            return;
        }
        const int slot = int(grave->getCards().indexOf(card));
        const QString name = card->getName();
        moveCards(ges, owner, grave, {card}, to, x);
        if (destination == QLatin1String(ZoneNames::TABLE)) {
            game->applyEnterReplacements(ges); // enters tapped, as a card put onto the battlefield by hand does
        }
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        undoStep.playerId = owner->getPlayerId();
        undoStep.cardId = card->getId();
        undoStep.data.insert(QStringLiteral("zone"), destination);
        undoStep.data.insert(QStringLiteral("slot"), slot);
        undoStep.data.insert(QStringLiteral("name"), name);
        undoStep.data.insert(QStringLiteral("bottom"), x == -1);
        undoSteps.append(undoStep);

        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::GRAVEYARD_CARD_MOVED);
        notice.set_card_id(card->getId());
        notice.set_card_name(nameOf(card).toStdString());
        notice.set_zone_name(destination.toStdString());
        notice.set_reason(owner->getPlayerName().toStdString());
        ges.enqueueGameEvent(notice, owner->getPlayerId());
    }

private:
    Server_Game *game;
    Server_Card *card;
    Server_Player *owner;
    QString destination;
    int x;
};

class ZoneHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("ChangeZone")};
    }

    /// A graveyard card can be the target. Battlefield-origin links answer the valid-target query themselves
    /// (legalTargets), so the graveyards are not listed for them.
    QStringList targetZones() const override
    {
        return {ZoneNames::TABLE, ZoneNames::GRAVE};
    }

    bool multipleTargets() const override
    {
        return true;
    }

    bool legalTargets(const rules::ScriptAbility &link,
                      const EffectPlanContext &ctx,
                      const Server_Card *spell,
                      Response_ValidTargets &out) const override
    {
        const QString origin = originZone(link);
        const QString valid = link.param(QStringLiteral("ValidTgts")).trimmed();
        const rules::TargetSpec spec = rules::TargetSpec::parse(valid);
        if (origin.isEmpty() || !spec.isSupported() || !spec.hasCards) {
            return false; // the generic query reports why
        }
        out.set_status(Response_ValidTargets::OK);
        for (Server_Player *player : ctx.players) {
            Server_CardZone *zone = player->getZones().value(origin);
            for (const Server_Card *card : zone ? zone->getCards() : QList<Server_Card *>()) {
                if (card == spell) {
                    continue;
                }
                rules::CardFacts facts = serverrules::factsOf(*ctx.library, card, player == ctx.caster, false);
                if (origin == QLatin1String(ZoneNames::GRAVE)) {
                    facts.ownerKnown = true; // a graveyard is its owner's
                    facts.youOwn = player == ctx.caster;
                }
                const rules::Match m = spec.cards.matches(facts);
                if (m == rules::Match::No) {
                    continue;
                }
                bool legal = m == rules::Match::Yes;
                bool blocked = false;
                if (origin == QLatin1String(ZoneNames::TABLE)) {
                    // Keywords that stop targeting are only read from the card's own script.
                    const rules::CardFace *face = card->getFaceDown() ? nullptr : serverrules::faceOf(*ctx.library, card);
                    for (const QString &keyword : face ? face->keywords : QStringList()) {
                        const QString name = keyword.section(QLatin1Char(':'), 0, 0).trimmed();
                        if (name == QLatin1String("Shroud") ||
                            (name.startsWith(QLatin1String("Hexproof")) && player != ctx.caster)) {
                            blocked = true;
                        } else if (name.startsWith(QLatin1String("Protection")) || name.startsWith(QLatin1String("Ward"))) {
                            legal = false; // can't tell: listed as unknown
                        }
                    }
                }
                if (blocked) {
                    continue;
                }
                Response_ValidTargets::CardRef *ref = legal ? out.add_legal_cards() : out.add_unknown_cards();
                ref->set_player_id(player->getPlayerId());
                ref->set_card_id(card->getId());
                if (origin != QLatin1String(ZoneNames::TABLE)) {
                    ref->set_zone(origin.toStdString());
                }
            }
        }
        return true;
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        const rules::ZoneMoveSpec spec = rules::ZoneMoveSpec::parse(link);
        if (!spec.unsupported.isEmpty() || spec.origins.size() != 1 || !spec.hasDestination) {
            return QStringLiteral("this ChangeZone is not resolved by the server yet");
        }
        const QString origin = zoneNameFor(spec.origins.first());
        const QString destination = zoneNameFor(spec.destination);
        if (!ctx.targeted) {
            return QStringLiteral("a ChangeZone without a target is not resolved by the server yet");
        }
        // Forge's library positions: 0 is the top, -1 the bottom.
        const int x = spec.hasLibraryPosition && spec.libraryPosition == -1 ? -1 : 0;
        const QList<EffectTarget> targets =
            !ctx.targets.isEmpty() ? ctx.targets
                                   : QList<EffectTarget>{{ctx.targetPlayer, ctx.targetCard, ctx.targetController}};
        for (const EffectTarget &each : targets) {
            if (!each.card) {
                return QStringLiteral("this spell targets a card, not a player");
            }
            if (origin == QLatin1String(ZoneNames::TABLE)) {
                if (const QString reason = planFromBattlefield(ctx, each.card, each.controller, destination, x, out);
                    !reason.isEmpty()) {
                    return reason;
                }
            } else if (origin == QLatin1String(ZoneNames::GRAVE)) {
                if (const QString reason = planFromGraveyard(ctx, each.card, each.controller, destination, x, out);
                    !reason.isEmpty()) {
                    return reason;
                }
            } else {
                return QStringLiteral("ChangeZone from %1 is not resolved by the server yet")
                    .arg(link.param(QStringLiteral("Origin")));
            }
        }
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        Server_Player *owner = findLivePlayer(game, step.playerId);
        const QString zoneName = step.data.value(QStringLiteral("zone")).toString();
        Server_CardZone *grave = owner ? owner->getZones().value(ZoneNames::GRAVE) : nullptr;
        Server_CardZone *to = owner ? owner->getZones().value(zoneName) : nullptr;
        if (!grave || !to) {
            return QStringLiteral("a player's zones are unavailable");
        }
        const QString name = step.data.value(QStringLiteral("name")).toString();
        if (zoneName == QLatin1String(ZoneNames::DECK)) {
            const QList<Server_Card *> &cards = to->getCards();
            const int idx = step.data.value(QStringLiteral("bottom")).toBool() ? int(cards.size()) - 1 : 0;
            if (idx < 0 || cards.at(idx)->getName() != name) {
                return QStringLiteral("%1 is no longer at its expected position in %2's library")
                    .arg(name, owner->getPlayerName());
            }
        } else if (!to->getCard(step.cardId)) {
            return QStringLiteral("%1 is no longer in %2's %3").arg(name, owner->getPlayerName(), zoneName);
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges) const override
    {
        Server_Player *owner = findLivePlayer(game, step.playerId);
        const QString zoneName = step.data.value(QStringLiteral("zone")).toString();
        Server_CardZone *grave = owner->getZones().value(ZoneNames::GRAVE);
        Server_CardZone *from = owner->getZones().value(zoneName);
        CardToMove back;
        if (zoneName == QLatin1String(ZoneNames::DECK)) {
            // The library addresses cards by position.
            back.set_card_id(step.data.value(QStringLiteral("bottom")).toBool() ? int(from->getCards().size()) - 1 : 0);
        } else {
            back.set_card_id(step.cardId);
        }
        const int slot = qMin(step.data.value(QStringLiteral("slot")).toInt(), int(grave->getCards().size()));
        owner->moveCard(ges, from, {&back}, grave, slot, 0);
    }

private:
    /// The zone (ZoneNames) the link's target is in, or an empty string for origins the family does not handle.
    static QString originZone(const rules::ScriptAbility &link)
    {
        rules::ZoneMoveSpec::Zone zone;
        if (!rules::ZoneMoveSpec::zoneFromName(link.param(QStringLiteral("Origin")).trimmed(), zone)) {
            return {};
        }
        const QString name = zoneNameFor(zone);
        return name == QLatin1String(ZoneNames::TABLE) || name == QLatin1String(ZoneNames::GRAVE) ? name : QString();
    }

    static QString planFromBattlefield(const EffectPlanContext &ctx,
                                       Server_Card *card,
                                       Server_Player *controller,
                                       const QString &destination,
                                       int x,
                                       EffectPlan &out)
    {
        if (!card->getZone() || card->getZone()->getName() != QLatin1String(ZoneNames::TABLE) || !controller) {
            return QStringLiteral("%1 is not on the battlefield").arg(nameOf(card));
        }
        if (ctx.isLeaving && ctx.isLeaving(card)) {
            return QStringLiteral("%1 would leave the battlefield twice; resolve it by hand").arg(nameOf(card));
        }
        if (ctx.isDamaged && ctx.isDamaged(card)) {
            return QStringLiteral("%1 is damaged and would also leave the battlefield; resolve it by hand")
                .arg(nameOf(card));
        }
        if (const Server_Card *replacer =
                effectsupport::blockingReplacer(*ctx.library, ctx.players, rules::ReplacementSpec::MoveEvent, card,
                                                QStringLiteral("Battlefield"), forgeZone(destination))) {
            return QStringLiteral("%1 changes where cards go; resolve it by hand").arg(nameOf(replacer));
        }
        Server_Player *owner = nullptr;
        if (const QString reason = findOwner(ctx.game, card, controller, owner); !reason.isEmpty()) {
            return reason;
        }
        if (ctx.markLeaving) {
            ctx.markLeaving(card);
        }
        out.effects.append(std::make_shared<LeaveBattlefieldEffect>(card, controller, owner, destination, x));
        return {};
    }

    static QString planFromGraveyard(const EffectPlanContext &ctx,
                                     Server_Card *card,
                                     Server_Player *owner,
                                     const QString &destination,
                                     int x,
                                     EffectPlan &out)
    {
        Server_CardZone *grave = owner ? owner->getZones().value(ZoneNames::GRAVE) : nullptr;
        if (!card->getZone() || card->getZone()->getName() != QLatin1String(ZoneNames::GRAVE) || !grave ||
            grave->getCard(card->getId()) != card) {
            return QStringLiteral("%1 is not in a graveyard").arg(nameOf(card));
        }
        if (destination == QLatin1String(ZoneNames::GRAVE) || destination.isEmpty()) {
            return QStringLiteral("this ChangeZone is not resolved by the server yet");
        }
        if (card->getDestroyOnZoneChange() || card->getFaceDown()) {
            return QStringLiteral("%1 is a copy or face-down card; resolve it by hand").arg(nameOf(card));
        }
        if (const Server_Card *replacer =
                effectsupport::blockingReplacer(*ctx.library, ctx.players, rules::ReplacementSpec::MoveEvent, card,
                                                QStringLiteral("Graveyard"), forgeZone(destination))) {
            return QStringLiteral("%1 changes where cards go; resolve it by hand").arg(nameOf(replacer));
        }
        if (destination == QLatin1String(ZoneNames::TABLE)) {
            const rules::CardFace *face = serverrules::faceOf(*ctx.library, card);
            if (!face) {
                return QStringLiteral("no card script for %1; put it onto the battlefield by hand").arg(nameOf(card));
            }
            // These need a choice (a host to enchant, a clone's copy) or enter with counters the server can't place.
            for (const QString &type : {QStringLiteral("Aura"), QStringLiteral("Planeswalker"), QStringLiteral("Battle"),
                                        QStringLiteral("Saga")}) {
                if (hasTypeWord(face, type)) {
                    return QStringLiteral("%1 needs a choice or counters to enter; put it onto the battlefield by hand")
                        .arg(nameOf(card));
                }
            }
            for (const QString &keyword : face->keywords) {
                if (keyword.startsWith(QLatin1String("etbCounter")) || keyword.startsWith(QLatin1String("Enchant"))) {
                    return QStringLiteral("%1 enters with counters or a host; put it onto the battlefield by hand")
                        .arg(nameOf(card));
                }
            }
            if (rules::checkSupport(*face).vetoed) {
                return QStringLiteral("%1 has a static or replacement the server can't apply; put it onto the "
                                      "battlefield by hand")
                    .arg(nameOf(card));
            }
        }
        out.effects.append(std::make_shared<LeaveGraveyardEffect>(ctx.game, card, owner, destination, x));
        return {};
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeZoneHandler()
{
    return std::make_shared<ZoneHandler>();
}
