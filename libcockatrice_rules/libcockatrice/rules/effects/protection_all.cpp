// ProtectionAll: the support side. The resolve side is game/effects/protection_all_handler.cpp in the network library.
//
// "Creatures you control gain protection from the colour of your choice until end of turn": every permanent matching
// ValidCards$ gets the keyword until end of turn. Gains$ is a fixed colour list, `Choice` with `Choices$ AnyColor`, or
// `ChosenColor` (the colour the ability's permanent chose). ValidPlayers$ (protection for players) stays manual.

#include "../effect_registry.h"

namespace rules
{

namespace
{

QStringList checkProtectionAll(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidCards", "Gains", "Choices"};
    static const QSet<QString> colors = {"white", "blue", "black", "red", "green"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:ProtectionAll"));
    }
    if (!ability.has(QStringLiteral("ValidCards"))) {
        reasons.append(QStringLiteral("valid:ProtectionAll.nothing-valid"));
    }
    const QString gains = ability.param(QStringLiteral("Gains")).trimmed();
    if (gains == QLatin1String("Choice")) {
        if (ability.param(QStringLiteral("Choices")).trimmed() != QLatin1String("AnyColor")) {
            reasons.append(QStringLiteral("param:ProtectionAll.Choices"));
        }
    } else if (gains != QLatin1String("ChosenColor")) {
        bool ok = !gains.isEmpty();
        for (const QString &part : gains.split(QLatin1Char(','))) {
            ok = ok && colors.contains(part.trimmed());
        }
        if (!ok) {
            reasons.append(QStringLiteral("param:ProtectionAll.Gains"));
        }
    }
    return reasons;
}

} // namespace

void registerProtectionAllChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkProtectionAll;
    check.changesBoard = true;
    registry.add(QStringLiteral("ProtectionAll"), check);
}

} // namespace rules
