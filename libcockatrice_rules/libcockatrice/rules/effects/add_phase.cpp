// AddPhase (API-ADD-PHASE): the support side. The resolve side is game/effects/add_phase_handler.cpp in the
// network library.
//
// Supported: `ExtraPhase$` (Upkeep, Draw, Main1/Main, Combat, BeginCombat, EndCombat, Main2, End/Cleanup — the extra
// phase to insert; `Combat` inserts a whole extra combat, not just its first step), `AfterPhase$` (one of the same
// names; the phase the server is about to leave when the insertion happens, default the phase the effect resolves
// in), `NumPhases$` (an integer, or an SVar the server can count, default 1) and `FollowedBy$` (one of the same
// names; where to resume once every inserted phase is done, default wherever the game would otherwise have gone)
// and `ConditionPlayerTurn$` (`True`/`False`; gates the insertion on whether it is the resolving player's own turn
// when the insertion point is reached). Everything else is refused with its own reason, including
// `ExtraPhaseDelayedTrigger$` (Bumi, Unleashed's "until end of turn" follow-up stays manual).

#include "../count_expr.h"
#include "../effect_registry.h"
#include "add_phase.h"

namespace rules
{

namespace
{

QStringList checkAddPhase(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars)
{
    static const QSet<QString> allowed = {"ExtraPhase", "AfterPhase", "FollowedBy", "NumPhases",
                                           "ConditionPlayerTurn"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen, svars);
    if (!ability.has(QStringLiteral("ExtraPhase")) || !addphase::phaseNumber(ability.param(QStringLiteral("ExtraPhase")))) {
        reasons.append(QStringLiteral("phase:AddPhase.ExtraPhase"));
    }
    if (ability.has(QStringLiteral("AfterPhase")) && !addphase::phaseNumber(ability.param(QStringLiteral("AfterPhase")))) {
        reasons.append(QStringLiteral("phase:AddPhase.AfterPhase"));
    }
    if (ability.has(QStringLiteral("FollowedBy")) && !addphase::phaseNumber(ability.param(QStringLiteral("FollowedBy")))) {
        reasons.append(QStringLiteral("phase:AddPhase.FollowedBy"));
    }
    if (ability.has(QStringLiteral("NumPhases"))) {
        const QString text = ability.param(QStringLiteral("NumPhases")).trimmed();
        bool integer = false;
        text.toInt(&integer);
        if (!integer && !(svars && CountExpr::parseAmount(text, *svars).isSupported() &&
                          !CountExpr::parseAmount(text, *svars).usesTarget())) {
            reasons.append(QStringLiteral("expr:AddPhase.NumPhases"));
        }
    }
    if (ability.has(QStringLiteral("ConditionPlayerTurn"))) {
        const QString value = ability.param(QStringLiteral("ConditionPlayerTurn")).trimmed();
        if (value != QLatin1String("True") && value != QLatin1String("False")) {
            reasons.append(QStringLiteral("value:AddPhase.ConditionPlayerTurn"));
        }
    }
    return reasons;
}

} // namespace

namespace addphase
{

bool phaseNumber(const QString &name, int *out)
{
    static const QHash<QString, int> names = {
        {QStringLiteral("Untap"), 0},        {QStringLiteral("Upkeep"), 1},     {QStringLiteral("Draw"), 2},
        {QStringLiteral("Main1"), 3},        {QStringLiteral("Main"), 3},       {QStringLiteral("BeginCombat"), 4},
        {QStringLiteral("Combat"), 4},       {QStringLiteral("DeclareAttackers"), 5},
        {QStringLiteral("DeclareBlockers"), 6}, {QStringLiteral("CombatDamage"), 7},
        {QStringLiteral("EndCombat"), 8},    {QStringLiteral("Main2"), 9},      {QStringLiteral("End"), 10},
        {QStringLiteral("Cleanup"), 10},
    };
    const auto it = names.constFind(name.trimmed());
    if (it == names.constEnd()) {
        return false;
    }
    if (out) {
        *out = it.value();
    }
    return true;
}

bool phaseNumber(const QString &name)
{
    return phaseNumber(name, nullptr);
}

/// `ExtraPhase$ Combat` inserts a whole extra combat (begin combat through end of combat), not only its first step;
/// every other name is a single phase, so its own exit is the insertion itself.
int extraPhaseExit(const QString &name, int startPhase)
{
    return name.trimmed() == QLatin1String("Combat") ? 8 : startPhase;
}

} // namespace addphase

void registerAddPhaseChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = [](const ScriptAbility &ability, bool playerChosen) {
        return checkAddPhase(ability, playerChosen, nullptr);
    };
    check.checkWithSvars = checkAddPhase;
    check.changesBoard = false;
    registry.add(QStringLiteral("AddPhase"), check);
}

} // namespace rules
