#include "panharmonicon_static.h"

#include "script_support.h"

#include <QSet>

namespace rules
{

PanharmoniconStatic PanharmoniconStatic::parse(const ScriptAbility &ability)
{
    PanharmoniconStatic result;
    if (!ability.isValid() || ability.kind != QLatin1String("Mode") || ability.api != QLatin1String("Panharmonicon")) {
        return result;
    }
    result.isPanharmonicon = true;

    static const QSet<QString> allowed = {"ValidMode", "ValidCard", "ValidCause", "Destination"};
    for (const auto &[key, value] : ability.params) {
        if (isIgnoredParam(key) || allowed.contains(key)) {
            continue;
        }
        result.reasons.append(QStringLiteral("param:") + key);
    }

    const QStringList modes = ability.param(QStringLiteral("ValidMode")).trimmed().split(QLatin1Char(','), Qt::SkipEmptyParts);
    bool entering = !modes.isEmpty();
    for (const QString &mode : modes) {
        entering = entering && (mode.trimmed() == QLatin1String("ChangesZone") || mode.trimmed() == QLatin1String("ChangesZoneAll"));
    }
    if (!entering || ability.param(QStringLiteral("Destination")).trimmed() != QLatin1String("Battlefield")) {
        result.reasons.append(QStringLiteral("mode:") + ability.param(QStringLiteral("ValidMode"), QStringLiteral("(none)")));
    }

    const QString card = ability.param(QStringLiteral("ValidCard")).trimmed();
    const QString cause = ability.param(QStringLiteral("ValidCause")).trimmed();
    result.validCard = ValidSelector::parse(card);
    result.validCause = ValidSelector::parse(cause);
    if (card.isEmpty() || !result.validCard.isSupported()) {
        result.reasons.append(QStringLiteral("valid:ValidCard.") + card);
    }
    if (cause.isEmpty() || !result.validCause.isSupported()) {
        result.reasons.append(QStringLiteral("valid:ValidCause.") + cause);
    }
    return result;
}

} // namespace rules
