// Animate: the resolve side. The support side is libcockatrice/rules/effects/animate.cpp.
//
// An Animate until end of turn is an EndOfTurnBuff on one permanent (set power and toughness, added types, granted
// keywords). Server_Game keeps it with the other buffs, so the turn-ended hook clears it, a card leaving the
// battlefield drops it, and undoing the resolve removes it. The P/T compute reads the set P/T as the base (layer 7b),
// factsOf adds the types, and combat reads the keywords. Generic over every card: the numbers and types come from the
// link and no card name is looked at. AnimateAll, colours, removed types, other durations, abilities and triggers stay
// manual (rules::AnimateSpec lists them in `unsupported`).

#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include <libcockatrice/rules/animate_spec.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/utility/zone_names.h>
#include <optional>

using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("Animate");

class AnimateEffect : public PlannedEffect
{
public:
    AnimateEffect(Server_Game *_game, const EndOfTurnBuff &_buff) : game(_game), buff(_buff)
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

class AnimateHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("Animate")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        const rules::CardFace *spellFace = ctx.spell && ctx.library ? serverrules::faceOf(*ctx.library, ctx.spell) : nullptr;
        const QMap<QString, QString> *svars = ctx.svars ? ctx.svars : spellFace ? &spellFace->svars : nullptr;
        static const QMap<QString, QString> none;
        const rules::AnimateSpec spec = rules::AnimateSpec::parse(link, svars ? *svars : none);
        if (!spec.isSupported() || spec.all || spec.defineTargeted || spec.duration != rules::AnimateSpec::EndOfTurn ||
            !spec.colors.isEmpty() || spec.overwriteColors || spec.removeCardTypes || spec.removeSubTypes ||
            (spec.powerIsExpr && spec.powerExpr.usesTarget()) ||
            (spec.toughnessIsExpr && spec.toughnessExpr.usesTarget()) || spec.hasPower != spec.hasToughness) {
            return QStringLiteral("this Animate is applied by hand");
        }
        Server_Card *card = nullptr;
        Server_AbstractPlayer *controller = nullptr;
        if (spec.hasTargets) {
            if (!ctx.targeted || !ctx.targetCard || ctx.targetZone != ZoneNames::TABLE) {
                return QStringLiteral("this effect needs a permanent as its target");
            }
            card = ctx.targetCard;
            controller = ctx.targetController;
        } else {
            card = ctx.sourcePermanent;
            if (!card || !card->getZone() || card->getZone()->getName() != ZoneNames::TABLE) {
                return QStringLiteral("the permanent to animate is not on the battlefield; do it by hand");
            }
            controller = card->getZone()->getPlayer();
        }
        if (!card || !controller || (ctx.isLeaving && ctx.isLeaving(card))) {
            return QStringLiteral("%1 is leaving the battlefield; animate it by hand").arg(card ? nameOf(card) : QString());
        }
        EndOfTurnBuff buff;
        buff.targetPlayerId = controller->getPlayerId();
        buff.targetCardId = card->getId();
        buff.sourceName = ctx.spell && !ctx.spell->getFaceDown() ? ctx.spell->getName() : QString();
        buff.addKeywords = spec.keywords;
        buff.addTypes = spec.types + spec.subTypes;
        if (spec.hasPower) {
            std::optional<int> power = spec.powerIsExpr ? std::nullopt : std::optional<int>(spec.power);
            std::optional<int> toughness = spec.toughnessIsExpr ? std::nullopt : std::optional<int>(spec.toughness);
            if ((spec.powerIsExpr || spec.toughnessIsExpr) && ctx.library) {
                const rules::BoardView board = serverrules::buildBoard(ctx.players, *ctx.library, ctx.caster,
                                                                       ctx.sourcePermanent, false);
                if (spec.powerIsExpr) {
                    power = spec.powerExpr.evaluate(board);
                }
                if (spec.toughnessIsExpr) {
                    toughness = spec.toughnessExpr.evaluate(board);
                }
            }
            if (!power || !toughness) {
                return QStringLiteral("this animation's power or toughness can't be worked out; apply it by hand");
            }
            buff.setsPT = true;
            buff.setPower = *power;
            buff.setToughness = *toughness;
        }
        out.effects.append(std::make_shared<AnimateEffect>(ctx.game, buff));
        return {};
    }

    QString checkUndo(Server_Game *, const ResolveUndoStep &) const override
    {
        return {}; // an animation that already ended with the turn leaves nothing to take back
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &) const override
    {
        game->removeEotBuffs(step.addedBuffs);
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeAnimateHandler()
{
    return std::make_shared<AnimateHandler>();
}
