// Fight: the support side. The resolve side is game/effects/fight_handler.cpp in the network library.

#include "../effect_registry.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

/// `Fight` with two creature targets (`TargetMin$ 2 | TargetMax$ 2`): each deals damage equal to its power to the
/// other. Fights against Defined$ creatures, extra target restrictions and anything else stay manual.
QStringList checkFight(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidTgts", "TargetMin", "TargetMax"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (!ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:none"));
        return reasons;
    }
    if (TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
        reasons.append(QStringLiteral("valid:Player"));
    }
    if (ability.param(QStringLiteral("TargetMin")).trimmed() != QLatin1String("2") ||
        ability.param(QStringLiteral("TargetMax")).trimmed() != QLatin1String("2")) {
        reasons.append(QStringLiteral("targets:Fight.count"));
    }
    return reasons;
}

} // namespace

void registerFightChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkFight;
    check.changesBoard = true;
    registry.add(QStringLiteral("Fight"), check);
}

} // namespace rules
