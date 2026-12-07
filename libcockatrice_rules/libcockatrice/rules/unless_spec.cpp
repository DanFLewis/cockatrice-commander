#include "unless_spec.h"

#include <QRegularExpression>

namespace rules
{

namespace
{
bool isUnlessKey(const QString &key)
{
    return key == QLatin1String("UnlessCost") || key == QLatin1String("UnlessPayer") ||
           key == QLatin1String("UnlessSwitched") || key == QLatin1String("UnlessPerCounter");
}
} // namespace

UnlessSpec UnlessSpec::parse(const ScriptAbility &link, const QMap<QString, QString> *svars)
{
    UnlessSpec spec;
    if (!link.isValid() || !link.has(QStringLiteral("UnlessCost"))) {
        return spec;
    }
    spec.present = true;
    const QString costText = link.param(QStringLiteral("UnlessCost")).trimmed();
    static const QRegularExpression nameRegex{QStringLiteral("^[A-Za-z][A-Za-z0-9_]*$")};
    if (svars && nameRegex.match(costText).hasMatch() && svars->contains(costText)) {
        // UNLESS-VARIABLE-MANA: the amount is a count of generic mana, worked out when the unless is planned.
        const CountExpr expr = CountExpr::parseAmount(costText, *svars);
        if (expr.isSupported()) {
            spec.variable = true;
            spec.amountText = costText;
        } else {
            spec.unsupported.append(QStringLiteral("unless:cost:") + costText + QLatin1Char(':') +
                                    (expr.unsupported.isEmpty() ? QStringLiteral("count") : expr.unsupported.first()));
        }
    } else {
        spec.cost = Cost::parse(costText);
    }
    // Mana only: no tap, no life, sacrifice or discard parts, no X.
    if (!spec.variable && spec.unsupported.isEmpty() && (spec.cost.empty || spec.cost.mana.isEmpty() || spec.cost.mana.noCost || spec.cost.tap || spec.cost.untap ||
        !spec.cost.parts.isEmpty() || !spec.cost.unknownTokens.isEmpty() || !spec.cost.isSupported())) {
        spec.unsupported.append(QStringLiteral("unless:cost:") + costText);
    }
    // "Counter target spell unless its controller pays": Forge's Counter defaults the payer to the target's controller.
    const QString fallback =
        link.api == QLatin1String("Counter") ? QStringLiteral("TargetedController") : QStringLiteral("You");
    const QString payer = link.param(QStringLiteral("UnlessPayer"), fallback).trimmed();
    if (payer == QLatin1String("You")) {
        spec.payer = Payer::You;
    } else if (payer == QLatin1String("TargetedController")) {
        spec.payer = Payer::Targeted; // read from the link's own target once targets are known (needs ValidTgts$)
    } else if (payer == QLatin1String("TriggeredCardController") || payer == QLatin1String("TriggeredPlayer")) {
        spec.payer = Payer::Triggering;
    } else if (payer == QLatin1String("TriggeredActivator")) {
        spec.payer = Payer::Triggering; // the SpellCast event's player is the caster; checkAbilityLink gates the scope
        spec.activator = true;
    } else {
        spec.unsupported.append(QStringLiteral("unless:payer:") + payer);
    }
    if (link.has(QStringLiteral("UnlessSwitched"))) {
        const QString switched = link.param(QStringLiteral("UnlessSwitched")).trimmed();
        if (switched == QLatin1String("True")) {
            spec.switched = true;
        } else if (switched != QLatin1String("False")) {
            spec.unsupported.append(QStringLiteral("unless:switched:") + switched);
        }
    }
    if (link.has(QStringLiteral("UnlessPerCounter"))) {
        spec.perCounter = link.param(QStringLiteral("UnlessPerCounter")).trimmed();
        if (spec.perCounter.isEmpty() || spec.variable || spec.payer != Payer::You || spec.switched) {
            spec.unsupported.append(QStringLiteral("unless:per-counter"));
        }
    }
    return spec;
}

ScriptAbility UnlessSpec::stripped(const ScriptAbility &link)
{
    ScriptAbility result = link;
    result.params.clear();
    for (const auto &pair : link.params) {
        if (!isUnlessKey(pair.first)) {
            result.params.append(pair);
        }
    }
    return result;
}

} // namespace rules
