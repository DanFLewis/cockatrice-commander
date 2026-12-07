// Goad: the resolve side. The support side is libcockatrice/rules/effects/goad.cpp.
//
// A goaded creature attacks each combat if able and attacks a player other than the goader if able (CR 701.15). The
// goad is an EndOfTurnBuff (goadedBy) on the permanent, kept until the goader's next turn begins (untilControllerId,
// ended by Server_Game::clearUntilNextTurnAtTurnStart) and dropped when the permanent leaves the battlefield. Combat
// declarations are advisory: combatRestrictionIssues (server_combat_restrictions.cpp) reports a goaded creature that
// doesn't attack, or that attacks the goader while another opponent could be attacked. Undo removes the buff.
#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"

#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("Goad");

/// Grants the buff to one permanent. Undo drops it again; it is refused once the buff has lapsed.
class GrantEffect : public PlannedEffect
{
public:
    GrantEffect(Server_Game *_game,
                Server_Card *_card,
                Server_AbstractPlayer *_controller,
                int _casterId,
                const QString &_sourceName)
        : game(_game), card(_card), controller(_controller), casterId(_casterId), sourceName(_sourceName)
    {
    }

    void execute(GameEventStorage &, QList<ResolveUndoStep> &undoSteps) override
    {
        EndOfTurnBuff buff;
        buff.targetPlayerId = controller->getPlayerId();
        buff.targetCardId = card->getId();
        buff.sourceName = sourceName;
        buff.goadedBy = casterId;
        buff.untilControllerId = casterId;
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
    Server_Card *card;
    Server_AbstractPlayer *controller;
    int casterId;
    QString sourceName;
};

class Handler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("Goad")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        Server_Card *card = nullptr;
        Server_AbstractPlayer *controller = nullptr;
        if (link.has(QStringLiteral("ValidTgts"))) {
            if (!ctx.targeted || !ctx.targetCard || ctx.targetZone != ZoneNames::TABLE) {
                return QStringLiteral("this effect needs a permanent as its target");
            }
            card = ctx.targetCard;
            controller = ctx.targetController;
        } else {
            card = ctx.sourcePermanent;
            if (!card || !card->getZone() || card->getZone()->getName() != ZoneNames::TABLE) {
                return QStringLiteral("the permanent is not on the battlefield; do it by hand");
            }
            controller = card->getZone()->getPlayer();
        }
        if (!controller || !ctx.caster || (ctx.isLeaving && ctx.isLeaving(card))) {
            return QStringLiteral("%1 is leaving the battlefield; do it by hand").arg(nameOf(card));
        }
        const QString source = ctx.spell && !ctx.spell->getFaceDown() ? ctx.spell->getName() : QString();
        out.effects.append(
            std::make_shared<GrantEffect>(ctx.game, card, controller, ctx.caster->getPlayerId(), source));
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        for (const EndOfTurnBuff &buff : game->getEotBuffs()) {
            if (buff == step.addedBuffs.value(0)) {
                return {};
            }
        }
        return QStringLiteral("the goad has already lapsed or been undone");
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &) const override
    {
        game->removeEotBuffs(step.addedBuffs);
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeGoadHandler()
{
    return std::make_shared<Handler>();
}
