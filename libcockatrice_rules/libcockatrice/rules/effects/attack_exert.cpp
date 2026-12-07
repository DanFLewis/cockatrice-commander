// AttackExert: the support side. The resolve side is game/effects/attack_exert_handler.cpp in the network library.
// A synthetic link the server builds for an OptionalAttackCost offer (see optional_attack_cost.h): exert Self.

#include "../effect_registry.h"

namespace rules
{

namespace
{

QStringList checkAttackExert(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Defined"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (ability.param(QStringLiteral("Defined")).trimmed() != QLatin1String("Self")) {
        reasons.append(QStringLiteral("defined:AttackExert"));
    }
    return reasons;
}

} // namespace

void registerAttackExertChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkAttackExert;
    registry.add(QStringLiteral("AttackExert"), check);
}

} // namespace rules
