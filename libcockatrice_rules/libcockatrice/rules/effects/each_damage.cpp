// EachDamage: the support side. The resolve side is game/effects/each_damage_handler.cpp in the network library.
//
// "Each of these creatures deals damage equal to its power to that creature" (a one-sided fight). The damagers are
// `DefinedDamagers$` (ParentTarget, Targeted, Self, `Valid <selector>`, Remembered, ...) or `ValidCards$` (a selector
// over the battlefield); the recipients are the link's target (`ValidTgts$`) or `Defined$` cards, or with
// `EachToItself$ True` each damager itself. `NumDmg$` is a number, `Count$CardPower` / `Count$CardToughness` (each
// damager's own) or an amount the server works out. Player and planeswalker recipients, `ToEachOther$` and the
// other forms stay manual.

#include "../count_expr.h"
#include "../defined_spec.h"
#include "../effect_registry.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

QStringList checkEachDamage(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars)
{
    static const QSet<QString> allowed = {"ValidTgts",    "TargetMin",  "TargetMax",
                                          "TargetUnique", "ValidCards", "EachToItself"};
    static const QSet<QString> mine = {"Defined", "DefinedDamagers", "NumDmg"};
    ScriptAbility rest = ability;
    rest.params.removeIf([](const QPair<QString, QString> &pair) { return mine.contains(pair.first); });
    QStringList reasons = checkLinkParams(rest, allowed, playerChosen, svars);
    const QString api = QStringLiteral("EachDamage");

    const bool hasDamagers = ability.has(QStringLiteral("DefinedDamagers"));
    const bool hasValidCards = ability.has(QStringLiteral("ValidCards"));
    if (hasDamagers == hasValidCards) {
        reasons.append(QStringLiteral("defined:EachDamage.damagers"));
    }
    if (hasDamagers) {
        reasons.append(
            DefinedSpec::parse(ability.param(QStringLiteral("DefinedDamagers")).trimmed()).reasons(api, true));
    }

    const QString itself = ability.param(QStringLiteral("EachToItself")).trimmed();
    if (ability.has(QStringLiteral("EachToItself"))) {
        if (itself != QLatin1String("True") || !hasValidCards || ability.has(QStringLiteral("ValidTgts")) ||
            ability.has(QStringLiteral("Defined"))) {
            reasons.append(QStringLiteral("param:EachDamage.EachToItself"));
        }
    } else if (ability.has(QStringLiteral("ValidTgts"))) {
        if (ability.has(QStringLiteral("Defined"))) {
            reasons.append(QStringLiteral("targets:EachDamage.defined"));
        } else if (TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
            reasons.append(QStringLiteral("valid:Player"));
        }
    } else if (ability.has(QStringLiteral("Defined"))) {
        reasons.append(DefinedSpec::parse(ability.param(QStringLiteral("Defined")).trimmed()).reasons(api, true));
    } else {
        reasons.append(QStringLiteral("defined:EachDamage.recipients"));
    }

    const QString amount = ability.param(QStringLiteral("NumDmg")).trimmed();
    bool integer = false;
    amount.toInt(&integer);
    if (!integer && amount != QLatin1String("Count$CardPower") && amount != QLatin1String("Count$CardToughness") &&
        !(svars && CountExpr::parseAmount(amount, *svars).isSupported())) {
        reasons.append(QStringLiteral("expr:EachDamage.NumDmg"));
    }
    reasons.removeDuplicates();
    return reasons;
}

} // namespace

void registerEachDamageChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.checkWithSvars = checkEachDamage;
    check.check = [](const ScriptAbility &ability, bool playerChosen) {
        return checkEachDamage(ability, playerChosen, nullptr);
    };
    check.changesBoard = true;
    registry.add(QStringLiteral("EachDamage"), check);
}

} // namespace rules
