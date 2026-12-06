// Phases: the support side (PHASING). The resolve side is game/effects/phases_handler.cpp in the network library.
//
// Supported: phasing out the targets (ValidTgts$, one or several), a Defined$ subject (Self, Targeted, Enchanted,
// Equipped, Valid <selector>...). Everything else on the link is refused with its own reason: AllValid$,
// PhaseInOrOut$, WontPhaseInNormal$, RememberAffected$, AnyNumber$, UnlessCost$, Tapped$, Condition*.

#include "../effect_registry.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

QStringList checkPhases(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidTgts", "TargetMin", "TargetMax", "Defined"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (ability.has(QStringLiteral("ValidTgts")) &&
        TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
        reasons.append(QStringLiteral("valid:Player"));
    }
    return reasons;
}

} // namespace

void registerPhasesChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkPhases;
    registry.add(QStringLiteral("Phases"), check);
}

} // namespace rules
