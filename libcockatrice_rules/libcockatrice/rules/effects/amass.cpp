// Amass: the support side. The resolve side is game/effects/amass_handler.cpp in the network library.

#include "../effect_registry.h"

namespace rules
{

namespace
{

/// `Amass` with a creature type (`Type$`) and an integer count (`Num$`), for the caster. Anything else keeps it manual.
QStringList checkAmass(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Type", "Num"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:%1").arg(ability.api));
    }
    if (ability.param(QStringLiteral("Type")).trimmed().isEmpty()) {
        reasons.append(QStringLiteral("param:Amass.Type"));
    }
    if (ability.has(QStringLiteral("Num"))) {
        bool ok = false;
        const int amount = ability.param(QStringLiteral("Num")).trimmed().toInt(&ok);
        if (!ok || amount < 1) {
            const QString reason = QStringLiteral("expr:%1.Num").arg(ability.api);
            if (!reasons.contains(reason)) {
                reasons.append(reason);
            }
        }
    }
    return reasons;
}

} // namespace

void registerAmassChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkAmass;
    check.changesBoard = true;
    registry.add(QStringLiteral("Amass"), check);
}

} // namespace rules
