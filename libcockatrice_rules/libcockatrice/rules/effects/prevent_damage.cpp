// PreventDamage: the support side. The resolve side is game/effects/prevent_damage_handler.cpp in the network
// library. A prevention shield ("prevent the next N damage that would be dealt to target creature this turn") on the
// ability's own permanent or on one targeted permanent. Players, Divided shields, sub-abilities and computed amounts
// stay manual.

#include "../effect_registry.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

QStringList checkPreventDamage(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidTgts", "TargetMin", "TargetMax", "Amount"};
    ScriptAbility rest = ability;
    rest.params.removeIf([](const QPair<QString, QString> &pair) { return pair.first == QLatin1String("Defined") || pair.first == QLatin1String("Amount"); });
    QStringList reasons = checkLinkParams(rest, allowed, playerChosen);
    const QString amount = ability.param(QStringLiteral("Amount"), QStringLiteral("1")).trimmed();
    bool ok = false;
    const int value = amount.toInt(&ok);
    if (amount != QLatin1String("All") && (!ok || value < 1)) {
        reasons.append(QStringLiteral("amount:PreventDamage"));
    }
    if (ability.has(QStringLiteral("ValidTgts"))) {
        if (ability.has(QStringLiteral("Defined"))) {
            reasons.append(QStringLiteral("targets:PreventDamage.defined"));
        } else if (TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
            reasons.append(QStringLiteral("valid:Player"));
        }
    } else if (ability.param(QStringLiteral("Defined")).trimmed() != QLatin1String("Self")) {
        reasons.append(QStringLiteral("defined:PreventDamage"));
    }
    return reasons;
}

} // namespace

void registerPreventDamageChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkPreventDamage;
    check.changesBoard = true;
    registry.add(QStringLiteral("PreventDamage"), check);
}

} // namespace rules
