// SetState (Transform and Flip): the support side. The resolve side is game/effects/set_state_handler.cpp in the
// network library. The parsing is rules::SetStateSpec (XFORM-S1a); only `Mode$ Transform` and `Mode$ Flip` on the
// source itself or one targeted permanent are resolved. TurnFaceUp, TurnFaceDown, Unspecialize and Meld stay manual.

#include "../effect_registry.h"
#include "../set_state_spec.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

QStringList checkSetState(const ScriptAbility &ability, bool)
{
    SetStateSpec spec;
    if (!SetStateSpec::parseAbility(nullptr, ability, spec)) {
        return {QStringLiteral("unparsed")};
    }
    // ConditionCheckSVar$ is the resolver's generic gate (script_support judges its expression and its timing).
    QStringList reasons = spec.reasons;
    reasons.removeAll(QStringLiteral("condition:CheckSVar"));
    if (spec.mode != SetStateSpec::Transform && spec.mode != SetStateSpec::Flip &&
        spec.mode != SetStateSpec::UnknownMode) {
        reasons.append(QStringLiteral("mode:") + SetStateSpec::modeName(spec.mode));
    }
    SetStateSpec::Condition condition = spec.condition;
    condition.checkSVar.clear();
    if (!condition.isEmpty()) {
        reasons.append(QStringLiteral("condition:SetState"));
    }
    if (spec.target == SetStateSpec::Targeted) {
        // No ValidTgts$ means `Defined$ Targeted`: the target of an earlier link (TARGETS-NONE-2).
        if (!spec.validTgts.isEmpty() && TargetSpec::parse(spec.validTgts).players != TargetSpec::None) {
            reasons.append(QStringLiteral("valid:Player"));
        }
    }
    reasons.removeDuplicates();
    return reasons;
}

} // namespace

void registerSetStateChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkSetState;
    registry.add(QStringLiteral("SetState"), check);
}

} // namespace rules
