// Tap and Untap: the support side. The resolve side is game/effects/tap_untap_handler.cpp in the network library.

#include "../effect_registry.h"
#include "../link_condition.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

/// RAMP-SEARCH: untap the cards an earlier link remembered ("then if you control four or more lands, untap that
/// land"), optionally gated by `ConditionPresent$` / `ConditionCompare$` counted when the link runs.
QStringList checkUntapRemembered(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Defined", "ConditionPresent", "ConditionCompare", "ConditionDefined"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    reasons.removeAll(QStringLiteral("defined:Untap.Remembered")); // read here
    reasons.append(LinkCondition::parse(ability).reasons);
    return reasons;
}

/// Taps or untaps the one targeted permanent (or, for Untap, the remembered cards); players can't be targeted.
QStringList checkTapUntap(const ScriptAbility &ability, bool playerChosen)
{
    if (ability.api == QLatin1String("Untap") && !ability.has(QStringLiteral("ValidTgts")) &&
        ability.param(QStringLiteral("Defined")).trimmed() == QLatin1String("Remembered")) {
        return checkUntapRemembered(ability, playerChosen);
    }
    static const QSet<QString> allowed = {"ValidTgts", "TargetMin", "TargetMax"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (!ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:none"));
    } else if (TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
        reasons.append(QStringLiteral("valid:Player"));
    }
    return reasons;
}

} // namespace

void registerTapUntapChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkTapUntap;
    registry.add(QStringLiteral("Tap"), check);
    registry.add(QStringLiteral("Untap"), check);
}

} // namespace rules
