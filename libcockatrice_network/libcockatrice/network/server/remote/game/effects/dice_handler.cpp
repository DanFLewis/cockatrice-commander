// RollDice and FlipCoin: the resolve side. The support side is libcockatrice/rules/effects/dice.cpp.
//
// The roll itself happens while the resolver expands the chain (server_card_effects.cpp): the result picks the
// sub-ability that is spliced in, so it is needed before anything runs. The resolver hands the link on with the
// result in RolledValue. This handler only announces it to every player, with the ordinary Event_RollDie the manual
// roll and coin-flip actions use (a coin is a two-sided die: 1 heads, 2 tails). Undo reverts the effects of the
// result's sub-ability through their own steps; the roll stays in the log and is never rolled again by an undo.
//
// ResultSVar$: the handler also stores the result under that SVar name in the plan context, so the amounts of the
// links planned after it (`LifeAmount$ Result`, `NumAtt$ +X`, `SVar$Result/Minus.1`) read the number rolled.

#include "../effect_handler.h"
#include "../server_game.h"
#include "../server_player.h"

#include "server_response_containers.h"

#include <libcockatrice/protocol/pb/event_roll_die.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/dice_spec.h>

namespace
{

class RollEffect : public PlannedEffect
{
public:
    RollEffect(Server_Player *_roller, int _sides, int _value, bool _isDie)
        : roller(_roller), sides(_sides), value(_value), isDie(_isDie)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &) override
    {
        Event_RollDie event;
        event.set_sides(static_cast<uint32_t>(sides));
        event.set_value(static_cast<uint32_t>(value));
        event.add_values(static_cast<uint32_t>(value));
        ges.enqueueGameEvent(event, roller->getPlayerId());
        // Mode$ RolledDie: a die was rolled (a coin flip is not one). The result rides as the event amount.
        if (isDie && roller->getGame()) {
            roller->getGame()->notePlayerEvent(rules::TriggerSpec::Event::RolledDie, roller->getPlayerId(), value);
        }
    }

private:
    Server_Player *roller;
    int sides;
    int value;
    bool isDie;
};

class DiceHandler : public EffectHandler
{
public:
    [[nodiscard]] QString family() const override
    {
        return QStringLiteral("Dice");
    }
    [[nodiscard]] QStringList apis() const override
    {
        return {QStringLiteral("RollDice"), QStringLiteral("FlipCoin")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        bool ok = false;
        const int value = link.param(rules::rolledParam()).toInt(&ok);
        if (!ok || !ctx.caster) {
            return QStringLiteral("this roll has no result to announce; resolve it by hand");
        }
        const rules::DiceSpec dice = rules::DiceSpec::parse(link);
        if (!dice.resultSVar.isEmpty()) {
            auto svars = std::make_shared<QMap<QString, QString>>(ctx.svars ? *ctx.svars : QMap<QString, QString>());
            svars->insert(dice.resultSVar, QStringLiteral("Number$%1").arg(value));
            ctx.svars = svars.get();
            ctx.rolledSvars = svars;
        }
        out.effects.append(std::make_shared<RollEffect>(ctx.caster, dice.sides, value, link.api == QLatin1String("RollDice")));
        return {};
    }

    QString checkUndo(Server_Game *, const ResolveUndoStep &) const override
    {
        return {};
    }
    void undo(Server_Game *, const ResolveUndoStep &, GameEventStorage &) const override
    {
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeDiceHandler()
{
    return std::make_shared<DiceHandler>();
}
