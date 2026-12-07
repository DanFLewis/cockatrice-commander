// AddTurn and SkipTurn: the support side. The resolve side is game/effects/extra_turn_handler.cpp in the network
// library.
//
// Supported: `Defined$` (You when absent) or a player `ValidTgts$`, and `NumTurns$` (an integer, or an SVar the
// server can count). Refused with their own reason: ExtraTurnDelayedTrigger$ (the "lose at the end of that turn"
// trigger), SkipUntap$, NoSchemes$, PlayerTurn$ and anything else.

#include "../count_expr.h"
#include "../effect_registry.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

QStringList checkExtraTurn(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars)
{
    static const QSet<QString> allowed = {"Defined", "ValidTgts", "TargetMin", "TargetMax", "NumTurns"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen, svars);
    if (ability.has(QStringLiteral("ValidTgts"))) {
        const TargetSpec spec = TargetSpec::parse(ability.param(QStringLiteral("ValidTgts")));
        if (spec.players == TargetSpec::None || !spec.cardTerms.isEmpty()) {
            reasons.append(QStringLiteral("valid:%1").arg(ability.param(QStringLiteral("ValidTgts"))));
        }
    }
    if (ability.has(QStringLiteral("NumTurns"))) {
        const QString text = ability.param(QStringLiteral("NumTurns")).trimmed();
        bool integer = false;
        text.toInt(&integer);
        if (!integer && !(svars && CountExpr::parseAmount(text, *svars).isSupported() &&
                          !CountExpr::parseAmount(text, *svars).usesTarget())) {
            reasons.append(QStringLiteral("expr:%1.NumTurns").arg(ability.api));
        }
    }
    return reasons;
}

} // namespace

void registerExtraTurnChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = [](const ScriptAbility &ability, bool playerChosen) {
        return checkExtraTurn(ability, playerChosen, nullptr);
    };
    check.checkWithSvars = checkExtraTurn;
    check.changesBoard = false;
    registry.add(QStringLiteral("AddTurn"), check);
    registry.add(QStringLiteral("SkipTurn"), check);
}

} // namespace rules
