// MustBlock: the resolve side. The support side is libcockatrice/rules/effects/must_block.cpp.
//
// "Target creature blocks this creature this turn if able" (COMBAT-REQS). Each blocker/attacker pair is an
// EndOfTurnBuff on the blocker (mustBlockAttackerPlayerId/CardId), ended with the other buffs when the turn ends and
// dropped when the blocker leaves the battlefield. The buff is server state held by the game, so a reconnecting
// client sees the same combat issues. Blocks stay advisory: combatRestrictionIssues (server_combat_restrictions.cpp)
// reports an untapped creature that could block the attacker and doesn't. Undo removes the buffs.
#include "../defined_resolver.h"
#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"

#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/defined_spec.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("MustBlock");

/// Grants one must-block buff. Undo drops it again; it is refused once the buff has lapsed.
class GrantEffect : public PlannedEffect
{
public:
    GrantEffect(Server_Game *_game, const EndOfTurnBuff &_buff) : game(_game), buff(_buff)
    {
    }

    void execute(GameEventStorage &, QList<ResolveUndoStep> &undoSteps) override
    {
        game->addEotBuffs({buff});
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        undoStep.playerId = buff.targetPlayerId;
        undoStep.cardId = buff.targetCardId;
        undoStep.addedBuffs = {buff};
        undoSteps.append(undoStep);
    }

private:
    Server_Game *game;
    EndOfTurnBuff buff;
};

bool onBattlefield(const Server_Card *card)
{
    return card && card->getZone() && card->getZone()->getName() == ZoneNames::TABLE;
}

class Handler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("MustBlock")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        // The creatures to be blocked: the ability's own permanent unless DefinedAttacker$ names others.
        QList<EffectTarget> attackers;
        const QString definedAttacker = link.param(QStringLiteral("DefinedAttacker")).trimmed();
        if (definedAttacker.isEmpty() || definedAttacker == QLatin1String("Self")) {
            if (!onBattlefield(ctx.sourcePermanent)) {
                return QStringLiteral("the creature to be blocked is not on the battlefield; do it by hand");
            }
            attackers.append({nullptr, ctx.sourcePermanent,
                              qobject_cast<Server_Player *>(ctx.sourcePermanent->getZone()->getPlayer())});
        } else if (definedAttacker == QLatin1String("ParentTarget")) {
            if (!onBattlefield(ctx.parentTargetCard)) {
                return QStringLiteral("the creature to be blocked is not a permanent the earlier link targeted; do "
                                      "it by hand");
            }
            attackers.append({nullptr, ctx.parentTargetCard,
                              qobject_cast<Server_Player *>(ctx.parentTargetCard->getZone()->getPlayer())});
        } else if (const QString reason = definedresolver::resolveCards(rules::DefinedSpec::parse(definedAttacker), ctx,
                                                                        ZoneNames::TABLE, attackers);
                   !reason.isEmpty()) {
            return reason;
        }
        if (attackers.size() > 1 && link.param(QStringLiteral("BlockAllDefined"))
                                            .trimmed()
                                            .compare(QLatin1String("True"), Qt::CaseInsensitive) != 0) {
            return QStringLiteral("the creature must block one of several attackers; choose it by hand");
        }

        // The creatures that must block: the target, or the cards Defined$ names.
        QList<EffectTarget> blockers;
        if (link.has(QStringLiteral("ValidTgts"))) {
            if (!ctx.targeted || !ctx.targetCard) {
                if (link.param(QStringLiteral("TargetMin")).trimmed() == QLatin1String("0")) {
                    return {}; // "up to one target creature" with none chosen
                }
                return QStringLiteral("this effect needs a creature as its target");
            }
            if (ctx.targetZone != ZoneNames::TABLE) {
                return QStringLiteral("this effect needs a creature on the battlefield as its target");
            }
            blockers.append({nullptr, ctx.targetCard, ctx.targetController});
        } else if (const QString reason = definedresolver::resolveCards(
                       rules::DefinedSpec::parse(link.param(QStringLiteral("Defined")).trimmed()), ctx,
                       ZoneNames::TABLE, blockers);
                   !reason.isEmpty()) {
            return reason;
        }

        const QString source = ctx.spell && !ctx.spell->getFaceDown() ? ctx.spell->getName() : QString();
        for (const EffectTarget &blocker : blockers) {
            if (!blocker.card || !blocker.controller) {
                return QStringLiteral("the creature that must block is not on the battlefield; do it by hand");
            }
            if (ctx.isLeaving && ctx.isLeaving(blocker.card)) {
                return QStringLiteral("%1 is leaving the battlefield; do it by hand").arg(nameOf(blocker.card));
            }
            for (const EffectTarget &attacker : attackers) {
                if (!attacker.card || !attacker.controller || attacker.card == blocker.card) {
                    continue;
                }
                EndOfTurnBuff buff;
                buff.targetPlayerId = blocker.controller->getPlayerId();
                buff.targetCardId = blocker.card->getId();
                buff.sourceName = source;
                buff.mustBlockAttackerPlayerId = attacker.controller->getPlayerId();
                buff.mustBlockAttackerCardId = attacker.card->getId();
                out.effects.append(std::make_shared<GrantEffect>(ctx.game, buff));
            }
        }
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        for (const EndOfTurnBuff &buff : game->getEotBuffs()) {
            if (buff == step.addedBuffs.value(0)) {
                return {};
            }
        }
        return QStringLiteral("the block requirement has already lapsed or been undone");
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &) const override
    {
        game->removeEotBuffs(step.addedBuffs);
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeMustBlockHandler()
{
    return std::make_shared<Handler>();
}
