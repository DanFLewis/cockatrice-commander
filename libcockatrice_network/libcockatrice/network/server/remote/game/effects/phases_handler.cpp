// Phases: the resolve side (PHASING). The support side is libcockatrice/rules/effects/phases.cpp.
// Phases out the targets or the Defined$ permanents (Self, Targeted, Enchanted, Valid <selector>...). The cards
// attached to them phase out with them; they all phase in at their controller's next untap step
// (Server_Game::phaseInActivePlayer). Nothing leaves the battlefield.

#include "../defined_resolver.h"
#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_combat.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_phasing.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/event_set_card_attr.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/defined_spec.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("Phases");
/// A mass phase-out larger than this is refused whole: half a board left for the wrath is worse than none.
constexpr int kMassCap = 200;

/// One cardId:playerId:indirect entry per card whose flag the effect set.
QString entry(const Server_Card *card, int playerId)
{
    return QStringLiteral("%1:%2:%3").arg(playerId).arg(card->getId()).arg(card->getPhasedOutIndirectly() ? 1 : 0);
}

class PhasesEffect : public PlannedEffect
{
public:
    PhasesEffect(Server_Game *_game, QList<EffectTarget> _subjects) : game(_game), subjects(std::move(_subjects))
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        QSet<Server_Card *> direct;
        for (const EffectTarget &each : subjects) {
            if (each.card && serverrules::exists(each.card)) {
                direct.insert(each.card);
            }
        }
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        const bool combatActive = game->getCombat().isActive();
        std::shared_ptr<CombatState> combatBefore;
        if (combatActive) {
            combatBefore = std::make_shared<CombatState>(game->getCombat());
        }
        QStringList changedEntries;
        QStringList wasAttacking;
        QList<Server_Card *> all;
        for (const EffectTarget &each : subjects) {
            if (!each.card || !each.controller) {
                continue;
            }
            for (Server_Card *card : phasing::phaseOut(ges, each.card, direct)) {
                const int ownerId = card->getZone() && card->getZone()->getPlayer() ? card->getZone()->getPlayer()->getPlayerId()
                                                                                     : each.controller->getPlayerId();
                changedEntries.append(entry(card, ownerId));
                if (card->getAttacking()) {
                    wasAttacking.append(QStringLiteral("%1:%2").arg(ownerId).arg(card->getId()));
                }
                all.append(card);
                if (combatActive) {
                    combat::cardLeft(game, ges, ownerId, card->getId());
                }
            }
        }
        if (all.isEmpty()) {
            return; // nothing to change or undo
        }
        // Anthems may have left; counts and P/T are read from the board that exists now.
        game->recomputeStatics(ges);
        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::PHASED_OUT);
        notice.set_card_id(all.first()->getId());
        notice.set_card_name(all.first()->getName().toStdString());
        notice.set_value(static_cast<int>(all.size()) - 1);
        ges.enqueueGameEvent(notice, subjects.first().controller->getPlayerId());
        undoStep.playerId = subjects.first().controller->getPlayerId();
        undoStep.combatBefore = combatBefore;
        undoStep.data.insert(QStringLiteral("cards"), changedEntries);
        undoStep.data.insert(QStringLiteral("wasAttacking"), wasAttacking);
        undoSteps.append(undoStep);
    }

private:
    Server_Game *game;
    QList<EffectTarget> subjects;
};

Server_Card *findCard(Server_Game *game, int playerId, int cardId)
{
    Server_Player *p = findLivePlayer(game, playerId);
    Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
    return table ? table->getCard(cardId) : nullptr;
}

class PhasesHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("Phases")};
    }

    bool multipleTargets() const override
    {
        return true;
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        QList<EffectTarget> subjects;
        if (!link.has(QStringLiteral("ValidTgts"))) {
            const QString defined = link.param(QStringLiteral("Defined")).trimmed();
            if (const QString reason = definedresolver::resolveCards(
                    rules::DefinedSpec::parse(defined.isEmpty() ? QStringLiteral("Self") : defined), ctx,
                    ZoneNames::TABLE, subjects);
                !reason.isEmpty()) {
                return reason;
            }
        } else {
            if (!ctx.targeted) {
                return QStringLiteral("Phases is not resolved by the server yet");
            }
            if (ctx.targets.isEmpty()) {
                if (ctx.targetCard) {
                    EffectTarget one;
                    one.card = ctx.targetCard;
                    one.controller = ctx.targetController;
                    subjects.append(one);
                }
            } else {
                for (const EffectTarget &each : ctx.targets) {
                    if (!each.card) {
                        return QStringLiteral("this spell targets a card, not a player");
                    }
                    subjects.append(each);
                }
            }
        }
        QList<EffectTarget> kept;
        for (const EffectTarget &each : subjects) {
            if (!each.card || !serverrules::exists(each.card) || (ctx.isLeaving && ctx.isLeaving(each.card))) {
                continue; // phased out already, or leaving: there is nothing to phase out
            }
            kept.append(each);
        }
        if (kept.size() > kMassCap) {
            return QStringLiteral("too many permanents to phase out at once (%1); do it by hand").arg(kept.size());
        }
        if (!kept.isEmpty()) {
            out.effects.append(std::make_shared<PhasesEffect>(ctx.game, kept));
        }
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        for (const QString &item : step.data.value(QStringLiteral("cards")).toStringList()) {
            const QStringList parts = item.split(QLatin1Char(':'));
            const Server_Card *card = findCard(game, parts.value(0).toInt(), parts.value(1).toInt());
            if (!card) {
                return QStringLiteral("a permanent that phased out is no longer on the battlefield");
            }
            if (!card->getPhasedOut()) {
                return QStringLiteral("%1 has phased in or been changed by hand since the resolve").arg(nameOf(card));
            }
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges) const override
    {
        for (const QString &item : step.data.value(QStringLiteral("cards")).toStringList()) {
            const QStringList parts = item.split(QLatin1Char(':'));
            if (Server_Card *card = findCard(game, parts.value(0).toInt(), parts.value(1).toInt())) {
                card->setPhasedOut(false);
                Event_SetCardAttr event;
                event.set_zone_name(std::string("table"));
                event.set_card_id(card->getId());
                event.set_attribute(AttrPhasedOut);
                event.set_attr_value("0");
                ges.enqueueGameEvent(event, parts.value(0).toInt());
            }
        }
        if (step.combatBefore) {
            game->getCombat() = *step.combatBefore;
            for (const QString &item : step.data.value(QStringLiteral("wasAttacking")).toStringList()) {
                const QStringList parts = item.split(QLatin1Char(':'));
                Server_Player *p = findLivePlayer(game, parts.value(0).toInt());
                const Server_Card *card = findCard(game, parts.value(0).toInt(), parts.value(1).toInt());
                if (p && card && !card->getAttacking()) {
                    p->setCardAttrHelper(ges, p->getPlayerId(), ZoneNames::TABLE, card->getId(), AttrAttacking,
                                         QStringLiteral("1"));
                }
            }
            combat::sendChanged(game, ges);
        }
        game->recomputeStatics(ges);
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makePhasesHandler()
{
    return std::make_shared<PhasesHandler>();
}
