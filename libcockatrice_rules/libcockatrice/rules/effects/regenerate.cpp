// Regenerate: the support side. The resolve side is game/effects/regenerate_handler.cpp in the network library.

#include "../effect_registry.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

/// `Regenerate` on the ability's own permanent (no target, or `Defined$ Self`) or on one targeted permanent.
/// Other Defined$ values (Enchanted, ParentTarget, a group of creatures) stay manual.
QStringList checkRegenerate(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidTgts", "Defined", "TargetMin", "TargetMax"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (ability.has(QStringLiteral("ValidTgts"))) {
        if (ability.has(QStringLiteral("Defined"))) {
            reasons.append(QStringLiteral("targets:Regenerate.defined"));
        } else if (TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
            reasons.append(QStringLiteral("valid:Player"));
        }
    } else if (ability.has(QStringLiteral("Defined")) &&
               ability.param(QStringLiteral("Defined")).trimmed() != QLatin1String("Self")) {
        reasons.append(QStringLiteral("defined:Regenerate"));
    }
    return reasons;
}

} // namespace

void registerRegenerateChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkRegenerate;
    check.changesBoard = true;
    registry.add(QStringLiteral("Regenerate"), check);
}

} // namespace rules
