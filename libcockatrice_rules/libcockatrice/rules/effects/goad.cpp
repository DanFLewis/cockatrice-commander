// Goad: the support side. The resolve side is game/effects/goad_handler.cpp in the network library.
//
// "Goad target creature" (CR 701.15): until the goader's next turn the creature attacks each combat if able and
// attacks a player other than the goader if able. The ability's own permanent or one targeted creature; the
// default duration only (Duration$ Permanent / AsLongAsInPlay and the like stay manual).

#include "../effect_registry.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

QStringList checkGoad(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidTgts", "TargetMin", "TargetMax"};
    ScriptAbility rest = ability;
    rest.params.removeIf([](const QPair<QString, QString> &pair) { return pair.first == QLatin1String("Defined"); });
    QStringList reasons = checkLinkParams(rest, allowed, playerChosen);
    if (ability.has(QStringLiteral("ValidTgts"))) {
        if (ability.has(QStringLiteral("Defined"))) {
            reasons.append(QStringLiteral("targets:Goad.defined"));
        } else if (TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
            reasons.append(QStringLiteral("valid:Player"));
        }
    } else if (ability.param(QStringLiteral("Defined")).trimmed() != QLatin1String("Self")) {
        reasons.append(QStringLiteral("defined:Goad"));
    }
    return reasons;
}

} // namespace

void registerGoadChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkGoad;
    check.changesBoard = true;
    registry.add(QStringLiteral("Goad"), check);
}

} // namespace rules
