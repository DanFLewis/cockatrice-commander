// RollDice and FlipCoin: the resolve side. The support side is libcockatrice/rules/effects/dice.cpp.
//
// The roll itself happens while the resolver expands the chain (server_card_effects.cpp): the result picks the
// sub-ability that is spliced in, so it is needed before anything runs. The resolver hands the link on with the
// result in RolledValue. This handler only announces it to every player, with the ordinary Event_RollDie the manual
// roll and coin-flip actions use (a coin is a two-sided die: 1 heads, 2 tails). Undo reverts the effects of the
// result's sub-ability through their own steps; the roll stays in the log and is never rolled again by an undo.

#include "../effect_handler.h"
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
    RollEffect(Server_Player *_roller, int _sides, int _value) : roller(_roller), sides(_sides), value(_value)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &) override
    {
        Event_RollDie event;
        event.set_sides(static_cast<uint32_t>(sides));
        event.set_value(static_cast<uint32_t>(value));
        event.add_values(static_cast<uint32_t>(value));
        ges.enqueueGameEvent(event, roller->getPlayerId());
    }

private:
    Server_Player *roller;
    int sides;
    int value;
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
        out.effects.append(std::make_shared<RollEffect>(ctx.caster, dice.sides, value));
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
