// RemoveFromCombat: the resolve side. The support side is libcockatrice/rules/effects/remove_from_combat.cpp.
//
// "Remove target creature from combat" (rule 506.4). The creature stops attacking and blocking:
// combat::removeFromCombat drops its attack and its blocker slots. What it blocked stays blocked (rule 509.1h) unless
// the link says UnblockCreaturesBlockedOnlyBy$ and it was the only blocker. A creature that isn't in combat is left
// alone. Undo puts the whole combat state back from the snapshot taken at resolve time and sets the attacking flag
// again.

#include "../defined_resolver.h"
#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_combat.h"
#include "../server_game.h"
#include "../server_player.h"

#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/defined_spec.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("RemoveFromCombat");
const QString kWasAttacking = QStringLiteral("wasAttacking");

class RemoveEffect : public PlannedEffect
{
public:
    RemoveEffect(Server_Game *_game, Server_Card *_card, int _playerId, bool _unblock)
        : game(_game), card(_card), playerId(_playerId), unblock(_unblock)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        const auto snapshot = std::make_shared<CombatState>(game->getCombat());
        const bool wasAttacking = card->getAttacking();
        if (!combat::removeFromCombat(game, ges, playerId, card->getId(), unblock)) {
            return; // not in combat: nothing happened, nothing to undo
        }
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        undoStep.playerId = playerId;
        undoStep.cardId = card->getId();
        undoStep.combatBefore = snapshot;
        undoStep.data.insert(kWasAttacking, wasAttacking);
        undoSteps.append(undoStep);
    }

private:
    Server_Game *game;
    Server_Card *card;
    int playerId;
    bool unblock;
};

class RemoveFromCombatHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("RemoveFromCombat")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        QList<EffectTarget> subjects;
        const QString defined = link.param(QStringLiteral("Defined")).trimmed();
        if (link.has(QStringLiteral("ValidTgts"))) {
            if (!ctx.targeted || !ctx.targetCard) {
                if (link.param(QStringLiteral("TargetMin")).trimmed() == QLatin1String("0")) {
                    return {};
                }
                return QStringLiteral("this effect needs a creature as its target");
            }
            if (ctx.targetZone != ZoneNames::TABLE) {
                return QStringLiteral("this effect needs a creature on the battlefield as its target");
            }
            subjects.append({nullptr, ctx.targetCard, ctx.targetController});
        } else if (!defined.isEmpty() && defined != QLatin1String("Self")) {
            if (const QString reason =
                    definedresolver::resolveCards(rules::DefinedSpec::parse(defined), ctx, ZoneNames::TABLE, subjects);
                !reason.isEmpty()) {
                return reason;
            }
        } else {
            Server_Card *card = ctx.sourcePermanent;
            if (!card || !card->getZone() || card->getZone()->getName() != ZoneNames::TABLE) {
                return QStringLiteral("the creature to remove from combat is not on the battlefield; do it by hand");
            }
            subjects.append({nullptr, card, qobject_cast<Server_Player *>(card->getZone()->getPlayer())});
        }
        const bool unblock = !link.param(QStringLiteral("UnblockCreaturesBlockedOnlyBy")).trimmed().isEmpty();
        for (const EffectTarget &each : subjects) {
            if (!each.card || !each.controller) {
                return QStringLiteral("the creature to remove from combat is not on the battlefield; do it by hand");
            }
            out.effects.append(
                std::make_shared<RemoveEffect>(ctx.game, each.card, each.controller->getPlayerId(), unblock));
        }
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
        if (!table || !table->getCard(step.cardId)) {
            return QStringLiteral("a creature removed from combat is no longer on the battlefield");
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        const Server_Card *card = p->getZones().value(ZoneNames::TABLE)->getCard(step.cardId);
        if (step.combatBefore) {
            game->getCombat() = *step.combatBefore;
        }
        if (step.data.value(kWasAttacking).toBool() && !card->getAttacking()) {
            p->setCardAttrHelper(ges, step.playerId, ZoneNames::TABLE, step.cardId, AttrAttacking, QStringLiteral("1"));
        }
        combat::sendChanged(game, ges);
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeRemoveFromCombatHandler()
{
    return std::make_shared<RemoveFromCombatHandler>();
}
