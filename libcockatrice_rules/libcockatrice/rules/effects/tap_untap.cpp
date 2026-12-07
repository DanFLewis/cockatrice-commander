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
/// TAP-DEFINED: with no ValidTgts the subject is `Defined$` (Self, Targeted, Enchanted, Equipped, Remembered...), and
/// Forge reads a missing `Defined$` as Self ("untap this artifact").
QStringList checkTapUntap(const ScriptAbility &ability, bool playerChosen)
{
    if (ability.api == QLatin1String("Untap") && !ability.has(QStringLiteral("ValidTgts")) &&
        ability.param(QStringLiteral("Defined")).trimmed() == QLatin1String("Remembered")) {
        return checkUntapRemembered(ability, playerChosen);
    }
    static const QSet<QString> allowed = {"ValidTgts", "TargetMin", "TargetMax", "Defined"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    // A missing Defined$ is Self, which needs nothing more; a named one was read by checkLinkParams.
    if (ability.has(QStringLiteral("ValidTgts")) && TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
        reasons.append(QStringLiteral("valid:Player"));
    }
    return reasons;
}

/// KW-CREW: the synthetic `AB$ Crew | CrewPower$ N` a `K:Crew:N` keyword expands to. Nothing else is read.
QStringList checkCrew(const ScriptAbility &ability, bool)
{
    static const QSet<QString> allowed = {"CrewPower", "Cost", "SpellDescription", "ActivationLimit"};
    QStringList reasons;
    bool numeric = false;
    ability.param(QStringLiteral("CrewPower")).trimmed().toInt(&numeric);
    if (!numeric) {
        reasons.append(QStringLiteral("crew:power"));
    }
    for (const auto &[key, value] : ability.params) {
        if (!allowed.contains(key)) {
            reasons.append(QStringLiteral("param:Crew.%1").arg(key));
        }
    }
    return reasons;
}

/// KW-STATION: the synthetic `AB$ Station` a `K:Station` keyword expands to. Nothing else is read.
QStringList checkStation(const ScriptAbility &ability, bool)
{
    static const QSet<QString> allowed = {"Cost", "SorcerySpeed", "SpellDescription"};
    QStringList reasons;
    for (const auto &[key, value] : ability.params) {
        if (!allowed.contains(key)) {
            reasons.append(QStringLiteral("param:Station.%1").arg(key));
        }
    }
    return reasons;
}

/// KW-SADDLE: the synthetic `AB$ Saddle | CrewPower$ N | SorcerySpeed$ True` a `K:Saddle:N` keyword expands to.
QStringList checkSaddle(const ScriptAbility &ability, bool)
{
    static const QSet<QString> allowed = {"CrewPower", "Cost", "SorcerySpeed", "SpellDescription"};
    QStringList reasons;
    bool numeric = false;
    ability.param(QStringLiteral("CrewPower")).trimmed().toInt(&numeric);
    if (!numeric) {
        reasons.append(QStringLiteral("saddle:power"));
    }
    for (const auto &[key, value] : ability.params) {
        if (!allowed.contains(key)) {
            reasons.append(QStringLiteral("param:Saddle.%1").arg(key));
        }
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
    registry.add(QStringLiteral("TapOrUntap"), check); // TAP-OR-UNTAP: the caster picks the direction when it resolves
    EffectCheck crew;
    crew.check = checkCrew;
    crew.changesBoard = true;
    registry.add(QStringLiteral("Crew"), crew);
    EffectCheck station;
    station.check = checkStation;
    station.changesBoard = true;
    registry.add(QStringLiteral("Station"), station);
    EffectCheck saddle;
    saddle.check = checkSaddle;
    saddle.changesBoard = true;
    registry.add(QStringLiteral("Saddle"), saddle);
}

} // namespace rules
