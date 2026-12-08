// TargetOnly: the support side. The resolve side is game/effects/target_only_handler.cpp in the network library.

#include "../effect_registry.h"

namespace rules
{

namespace
{

bool targetsAnyPlayer(const QString &validTgts)
{
    for (const QString &alternative : validTgts.trimmed().split(QLatin1Char(','))) {
        const QString part = alternative.trimmed();
        if (part == QLatin1String("Player") || part == QLatin1String("Opponent") || part == QLatin1String("You") ||
            part == QLatin1String("Any") || part.startsWith(QLatin1String("Player.")) ||
            part.startsWith(QLatin1String("Opponent.")) || part.startsWith(QLatin1String("You."))) {
            return true;
        }
    }
    return false;
}

/// `TargetOnly` chooses targets and does nothing else: the links after it read them as `Defined$ Targeted` /
/// `ParentTarget` or act on their own arrows. It is automated when it is a plain targeted link; a target in the graveyard
/// (`TgtZone$ Graveyard`) is listed and checked in that zone; other zones and `Origin$` stay manual.
/// `RememberObjects$ Targeted` / `ThisTargetedCard` remember this link's own card targets, like `RememberTargets$`.
QStringList checkTargetOnly(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidTgts", "TargetMin", "TargetMax", "TargetUnique",
                                          "TargetsWithSameController", "TargetsWithDifferentControllers",
                                          "RememberTargets", "RememberObjects",
                                          "TgtZone"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (!ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:none"));
    }
    if (ability.has(QStringLiteral("Origin"))) {
        reasons.append(QStringLiteral("targets:TargetOnly.Origin"));
    }
    // TGTZONE: the target is chosen on a battlefield (the default) or in any player's graveyard; Stack, Exile and the
    // other zones stay manual.
    if (ability.has(QStringLiteral("TgtZone"))) {
        const QString zone = ability.param(QStringLiteral("TgtZone")).trimmed();
        if (zone != QLatin1String("Battlefield") && zone != QLatin1String("Graveyard")) {
            reasons.append(QStringLiteral("targets:TargetOnly.TgtZone"));
        }
    }
    const QString remember = ability.param(QStringLiteral("RememberTargets")).trimmed();
    if (ability.has(QStringLiteral("RememberTargets")) && remember != QLatin1String("True") &&
        remember != QLatin1String("False")) {
        reasons.append(QStringLiteral("param:TargetOnly.RememberTargets"));
    }
    // Other values (`TargetedController`, ...) or player targets remember players or other objects, which are not kept.
    const QString objects = ability.param(QStringLiteral("RememberObjects")).trimmed();
    if (ability.has(QStringLiteral("RememberObjects")) &&
        ((objects != QLatin1String("Targeted") && objects != QLatin1String("ThisTargetedCard")) ||
         targetsAnyPlayer(ability.param(QStringLiteral("ValidTgts"))))) {
        reasons.append(QStringLiteral("param:TargetOnly.RememberObjects"));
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
