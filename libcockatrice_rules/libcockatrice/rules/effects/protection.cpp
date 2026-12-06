// Protection (gain protection from a colour until end of turn): the support side. The resolve side is
// game/effects/protection_handler.cpp in the network library.

#include "../effect_registry.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

const QStringList kColors = {"white", "blue", "black", "red", "green"};

/// `Gains$ Choice` with `Choices$ AnyColor`, or fixed colours (`Gains$ red`, `Gains$ black,red`), on the ability's own
/// permanent or one targeted permanent, until end of turn. Other choices, Duration$ and Defined$ stay manual.
QStringList checkProtection(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidTgts", "TargetMin", "TargetMax", "Gains", "Choices", "Defined"};
    ScriptAbility rest = ability;
    rest.params.removeIf([](const QPair<QString, QString> &pair) { return pair.first == QLatin1String("Defined"); });
    QStringList reasons = checkLinkParams(rest, allowed, playerChosen);
    if (ability.has(QStringLiteral("ValidTgts"))) {
        if (ability.has(QStringLiteral("Defined"))) {
            reasons.append(QStringLiteral("targets:Protection.defined"));
        } else if (TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
            reasons.append(QStringLiteral("valid:Player"));
        }
    } else if (ability.has(QStringLiteral("Defined")) &&
               ability.param(QStringLiteral("Defined")).trimmed() != QLatin1String("Self")) {
        reasons.append(QStringLiteral("defined:Protection"));
    }
    const QString gains = ability.param(QStringLiteral("Gains")).trimmed();
    if (gains == QLatin1String("Choice")) {
        if (ability.param(QStringLiteral("Choices")).trimmed() != QLatin1String("AnyColor")) {
            reasons.append(QStringLiteral("param:Protection.Choices"));
        }
    } else {
        bool ok = !gains.isEmpty();
        for (const QString &part : gains.split(QLatin1Char(','))) {
            ok = ok && kColors.contains(part.trimmed());
        }
        if (!ok) {
            reasons.append(QStringLiteral("param:Protection.Gains"));
        }
    }
    return reasons;
}

} // namespace

void registerProtectionChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkProtection;
    check.changesBoard = true;
    registry.add(QStringLiteral("Protection"), check);
}

} // namespace rules
