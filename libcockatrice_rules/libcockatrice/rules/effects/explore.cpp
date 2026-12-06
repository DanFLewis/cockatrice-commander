// Explore (CR 701.44): the support side. The resolve side is game/effects/explore_handler.cpp in the network library.
//
// The creature explores once (Num$ other than 1 stays manual), named by Defined$ (Self when absent). A creature chosen
// by a target (ValidTgts$) is not resolved by the server yet.

#include "../effect_registry.h"

namespace rules
{

namespace
{

QStringList checkExplore(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Defined", "Num"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:%1").arg(ability.api));
    }
    if (ability.has(QStringLiteral("Num")) && ability.param(QStringLiteral("Num")).trimmed() != QLatin1String("1")) {
        reasons.append(QStringLiteral("param:Explore.Num"));
    }
    return reasons;
}

} // namespace

void registerExploreChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkExplore;
    check.changesBoard = true;
    check.changesHand = true;
    registry.add(QStringLiteral("Explore"), check);
}

} // namespace rules
