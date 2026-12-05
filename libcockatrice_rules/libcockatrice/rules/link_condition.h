#ifndef COCKATRICE_RULES_LINK_CONDITION_H
#define COCKATRICE_RULES_LINK_CONDITION_H

#include "card_script.h"
#include "static_condition.h"
#include "valid_selector.h"

#include <QRegularExpression>
#include <QString>
#include <QStringList>

namespace rules
{

/**
 * RAMP-SEARCH: the `ConditionDefined$` / `ConditionPresent$` / `ConditionCompare$` gate on one chain link ("if you control
 * four or more lands, untap that land"; "put it onto the battlefield if it's a land card"). Only the two readable forms are
 * supported: `ConditionDefined$ Remembered` counts the remembered cards matching the selector; no `ConditionDefined$`
 * counts the permanents on the battlefield matching it (`YouCtrl` and the like are relative to the effect's controller).
 * `ConditionCompare$` is a literal such as `GE4`; the default is `GE1`. Anything else leaves reasons non-empty.
 */
struct LinkCondition
{
    bool present = false;       ///< the link carries a ConditionPresent$
    bool onRemembered = false;  ///< ConditionDefined$ Remembered: count the remembered cards, not the battlefield
    ValidSelector selector;
    ConditionCompare compare;
    QStringList reasons;        ///< why it can't be evaluated (`param:<api>.ConditionPresent` ...)

    [[nodiscard]] bool isSupported() const
    {
        return reasons.isEmpty();
    }

    /// Every condition key of @p link (a link with no condition parses as present == false, supported).
    static LinkCondition parse(const ScriptAbility &link)
    {
        LinkCondition out;
        const bool hasDefined = link.has(QStringLiteral("ConditionDefined"));
        const bool hasCompare = link.has(QStringLiteral("ConditionCompare"));
        const bool hasPresent = link.has(QStringLiteral("ConditionPresent"));
        if (!hasDefined && !hasCompare && !hasPresent) {
            return out;
        }
        const QString prefix = QStringLiteral("param:%1.").arg(link.api);
        if (!hasPresent) {
            out.reasons.append(prefix + QStringLiteral("ConditionPresent"));
            return out;
        }
        out.present = true;
        if (hasDefined) {
            if (link.param(QStringLiteral("ConditionDefined")).trimmed() == QLatin1String("Remembered")) {
                out.onRemembered = true;
            } else {
                out.reasons.append(prefix + QStringLiteral("ConditionDefined"));
            }
        }
        out.selector = ValidSelector::parse(link.param(QStringLiteral("ConditionPresent")).trimmed());
        if (!out.selector.isSupported()) {
            out.reasons.append(prefix + QStringLiteral("ConditionPresent"));
        }
        if (hasCompare) {
            static const QRegularExpression form(QStringLiteral("^(GE|GT|LE|LT|EQ|NE)(\\d+)$"));
            const QRegularExpressionMatch match = form.match(link.param(QStringLiteral("ConditionCompare")).trimmed());
            if (!match.hasMatch()) {
                out.reasons.append(prefix + QStringLiteral("ConditionCompare"));
            } else {
                const QString op = match.captured(1);
                out.compare.op = op == QLatin1String("GE")   ? ConditionCompare::GE
                                 : op == QLatin1String("GT") ? ConditionCompare::GT
                                 : op == QLatin1String("LE") ? ConditionCompare::LE
                                 : op == QLatin1String("LT") ? ConditionCompare::LT
                                 : op == QLatin1String("EQ") ? ConditionCompare::EQ
                                                             : ConditionCompare::NE;
                out.compare.value = match.captured(2).toInt();
            }
        }
        return out;
    }
};

} // namespace rules

#endif
