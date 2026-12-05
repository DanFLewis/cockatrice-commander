// RemoveCounter and MoveCounter where the player picks the kind of counter (CNT-S5): the support side. The resolve
// side is game/effects/counter_pick_handler.cpp in the network library.
//
// RemoveCounter takes the family over only for `CounterType$ Any` (a fixed kind stays with the built-in table, see
// EffectCheck::applies). MoveCounter is new: a fixed kind or Any, a fixed or computed amount, from the effect's own
// permanent onto a target permanent, or from a target permanent onto it. Anything else says why it stays manual.

#include "../effect_registry.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

bool isAnyKind(const ScriptAbility &ability)
{
    return ability.param(QStringLiteral("CounterType")).trimmed() == QLatin1String("Any");
}

QStringList checkCounterPick(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars = nullptr)
{
    const bool move = ability.api == QLatin1String("MoveCounter");
    static const QSet<QString> removeAllowed = {"CounterType", "CounterNum", "Defined", "ValidTgts", "TargetMin",
                                                "TargetMax"};
    static const QSet<QString> moveAllowed = {"CounterType", "CounterNum", "Defined", "Source",   "ValidTgts",
                                              "TargetMin",   "TargetMax",  "NonZero", "RememberPut"};
    QStringList reasons = checkLinkParams(ability, move ? moveAllowed : removeAllowed, playerChosen, svars);
    const QString counterType = ability.param(QStringLiteral("CounterType")).trimmed();
    const bool anyNum = move && ability.param(QStringLiteral("CounterNum")).trimmed() == QLatin1String("Any");
    if (anyNum) {
        reasons.removeAll(QStringLiteral("expr:MoveCounter.CounterNum"));
    }
    if (!ability.has(QStringLiteral("CounterType")) || counterType.isEmpty() ||
        counterType == QLatin1String("All") ||
        (counterType == QLatin1String("EachNotOn") && (!move || anyNum))) {
        reasons.append(QStringLiteral("counter:%1.type").arg(ability.api));
    }
    if (move && ability.has(QStringLiteral("NonZero"))) {
        const QString v = ability.param(QStringLiteral("NonZero")).trimmed();
        if ((v != QLatin1String("True") && v != QLatin1String("False")) || !anyNum) {
            reasons.append(QStringLiteral("param:MoveCounter.NonZero"));
        }
    }
    if (move && ability.has(QStringLiteral("RememberPut"))) {
        const QString v = ability.param(QStringLiteral("RememberPut")).trimmed();
        if (v != QLatin1String("True") && v != QLatin1String("False")) {
            reasons.append(QStringLiteral("param:MoveCounter.RememberPut"));
        }
    }
    const bool targeted = ability.has(QStringLiteral("ValidTgts"));
    if (targeted && TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
        reasons.append(QStringLiteral("valid:Player"));
    }
    if (!move) {
        // Remove from the one targeted permanent, or from the effect's own permanent.
        if (!targeted && !ability.has(QStringLiteral("Defined"))) {
            reasons.append(QStringLiteral("targets:none"));
        }
        return reasons;
    }
    // Move: one end is the effect's own permanent (Source$ Self or Defined$ Self), the other the one target.
    const bool sourceSelf = ability.param(QStringLiteral("Source")).trimmed() == QLatin1String("Self");
    if (ability.has(QStringLiteral("Source")) && !sourceSelf) {
        reasons.append(QStringLiteral("defined:MoveCounter.Source.%1").arg(ability.param(QStringLiteral("Source")).trimmed()));
    }
    if (!targeted || sourceSelf == ability.has(QStringLiteral("Defined"))) {
        // Needs a target plus exactly one of Source$ Self (target gets) and Defined$ Self (target gives).
        reasons.append(QStringLiteral("targets:MoveCounter"));
    }
    return reasons;
}

} // namespace

void registerCounterPickChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = [](const ScriptAbility &ability, bool playerChosen) {
        return checkCounterPick(ability, playerChosen, nullptr);
    };
    check.checkWithSvars = checkCounterPick;
    check.applies = [](const ScriptAbility &ability) {
        return ability.api == QLatin1String("MoveCounter") || isAnyKind(ability);
    };
    registry.add(QStringLiteral("RemoveCounter"), check);
    registry.add(QStringLiteral("MoveCounter"), check);
}

} // namespace rules
