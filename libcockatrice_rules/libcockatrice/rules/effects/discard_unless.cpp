#include "../effect_registry.h"
#include "../script_support.h"
#include "../valid_selector.h"

namespace rules
{

namespace
{

/// DISCARD-UNLESS: "discard N cards unless you discard a [type] card". Everything but UnlessType$ is judged as the
/// plain Discard link would be; the alternative needs a player who picks (Mode$ TgtChoose).
QStringList checkDiscardUnless(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars)
{
    ScriptAbility plain = ability;
    plain.params.removeIf([](const QPair<QString, QString> &p) { return p.first == QLatin1String("UnlessType"); });
    QStringList reasons = checkAbilityLink(plain, playerChosen, svars);
    if (ability.param(QStringLiteral("Mode")).trimmed() != QLatin1String("TgtChoose")) {
        reasons.append(QStringLiteral("param:Discard.UnlessType"));
    }
    for (const QString &part :
         ValidSelector::parse(ability.param(QStringLiteral("UnlessType")).trimmed()).unsupported) {
        reasons.append(QStringLiteral("valid:") + part);
    }
    return reasons;
}

} // namespace

void registerDiscardUnlessChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.applies = [](const ScriptAbility &ability) { return ability.has(QStringLiteral("UnlessType")); };
    check.check = [](const ScriptAbility &ability, bool playerChosen) {
        return checkDiscardUnless(ability, playerChosen, nullptr);
    };
    check.checkWithSvars = checkDiscardUnless;
    registry.add(QStringLiteral("Discard"), check);
}

} // namespace rules
