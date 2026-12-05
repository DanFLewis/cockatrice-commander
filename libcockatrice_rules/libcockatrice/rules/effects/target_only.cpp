// TargetOnly: the support side. The resolve side is game/effects/target_only_handler.cpp in the network library.

#include "../effect_registry.h"

namespace rules
{

namespace
{

/// `TargetOnly` chooses targets and does nothing else: the links after it read them as `Defined$ Targeted` /
/// `ParentTarget` or act on their own arrows. It is automated when it is a plain targeted link; a target in another
/// zone (`TgtZone$`, `Origin$`) stays manual, because the targeting path only lists battlefield cards for it.
QStringList checkTargetOnly(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidTgts", "TargetMin", "TargetMax", "TargetUnique",
                                          "TargetsWithSameController", "TargetsWithDifferentControllers",
                                          "RememberTargets"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (!ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:none"));
    }
    for (const QString &key : {QStringLiteral("TgtZone"), QStringLiteral("Origin")}) {
        if (ability.has(key)) {
            reasons.append(QStringLiteral("targets:TargetOnly.") + key);
        }
    }
    const QString remember = ability.param(QStringLiteral("RememberTargets")).trimmed();
    if (ability.has(QStringLiteral("RememberTargets")) && remember != QLatin1String("True") &&
        remember != QLatin1String("False")) {
        reasons.append(QStringLiteral("param:TargetOnly.RememberTargets"));
    }
    return reasons;
}

} // namespace

void registerTargetOnlyChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkTargetOnly;
    registry.add(QStringLiteral("TargetOnly"), check);
}

} // namespace rules
