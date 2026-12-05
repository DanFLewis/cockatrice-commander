// ImmediateTrigger: the support side. The resolve side is game/effects/immediate_trigger_handler.cpp in the network
// library. When its optional Remembered condition holds, it puts a reflexive trigger token on the controller's stack
// that resolves Execute$ on its own (letting the controller choose targets after the first half of the ability ran).

#include "../effect_registry.h"
#include "../static_condition.h"
#include "../valid_selector.h"

#include <QRegularExpression>
#include <QSet>

namespace rules
{

namespace
{

bool validLiteralCompare(const QString &text)
{
    static const QRegularExpression shape(QStringLiteral("^(EQ|NE|GE|GT|LE|LT)([0-9]+)$"));
    return shape.match(text.trimmed()).hasMatch();
}

QStringList checkImmediateTrigger(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars)
{
    static const QSet<QString> allowed = {"Execute", "ConditionDefined", "ConditionPresent", "ConditionCompare",
                                          "RememberObjects"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);

    const QString execute = ability.param(QStringLiteral("Execute")).trimmed();
    if (execute.isEmpty()) {
        reasons.append(QStringLiteral("param:ImmediateTrigger.Execute"));
    } else if (svars && !svars->contains(execute)) {
        reasons.append(QStringLiteral("svar-missing:") + execute);
    }

    const bool hasCondDef = ability.has(QStringLiteral("ConditionDefined"));
    const bool hasCondPres = ability.has(QStringLiteral("ConditionPresent"));
    const bool hasCondCmp = ability.has(QStringLiteral("ConditionCompare"));
    if (hasCondDef || hasCondPres || hasCondCmp) {
        if (ability.param(QStringLiteral("ConditionDefined")).trimmed() != QLatin1String("Remembered")) {
            reasons.append(QStringLiteral("param:ImmediateTrigger.ConditionDefined"));
        }
        const QString present = ability.param(QStringLiteral("ConditionPresent")).trimmed();
        const ValidSelector sel = ValidSelector::parse(present);
        if (present.isEmpty() || !sel.isSupported()) {
            reasons.append(QStringLiteral("param:ImmediateTrigger.ConditionPresent"));
        }
        if (hasCondCmp && !validLiteralCompare(ability.param(QStringLiteral("ConditionCompare")))) {
            reasons.append(QStringLiteral("param:ImmediateTrigger.ConditionCompare"));
        }
    }

    if (ability.has(QStringLiteral("RememberObjects"))) {
        const QString rem = ability.param(QStringLiteral("RememberObjects")).trimmed();
        if (rem != QLatin1String("TriggeredCardLKICopy")) {
            reasons.append(QStringLiteral("param:ImmediateTrigger.RememberObjects"));
        }
    }

    reasons.removeDuplicates();
    return reasons;
}

} // namespace

void registerImmediateTriggerChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = [](const ScriptAbility &ability, bool playerChosen) {
        return checkImmediateTrigger(ability, playerChosen, nullptr);
    };
    check.checkWithSvars = checkImmediateTrigger;
    registry.add(QStringLiteral("ImmediateTrigger"), check);
}

} // namespace rules
