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

    static const QSet<QString> allowed = {"ValidMode", "ValidCard", "ValidCause", "Destination", "Origin"};
    for (const auto &[key, value] : ability.params) {
        if (isIgnoredParam(key) || allowed.contains(key)) {
            continue;
        }
        result.reasons.append(QStringLiteral("param:") + key);
    }

    const QString validMode = ability.param(QStringLiteral("ValidMode")).trimmed();
    const QStringList modes = validMode.split(QLatin1Char(','), Qt::SkipEmptyParts);
    const QString origin = ability.param(QStringLiteral("Origin")).trimmed();
    const QString destination = ability.param(QStringLiteral("Destination")).trimmed();
    auto allIn = [&](const QStringList &names) {
        for (const QString &mode : modes) {
            if (!names.contains(mode.trimmed())) {
                return false;
            }
        }
        return !modes.isEmpty();
    };
    bool needsCause = true;
    if (modes.isEmpty()) {
        result.mode = Mode::Any;
        needsCause = false;
    } else if (allIn({"ChangesZone", "ChangesZoneAll"}) && destination == QLatin1String("Battlefield") && origin.isEmpty()) {
        result.mode = Mode::Entered;
    } else if (allIn({"ChangesZone", "ChangesZoneAll"}) && origin == QLatin1String("Battlefield") &&
               destination == QLatin1String("Graveyard")) {
        result.mode = Mode::Dying;
    } else if (allIn({"Attacks", "AttackersDeclared", "AttackersDeclaredOneTarget"})) {
        result.mode = Mode::Attacks;
    } else if (allIn({"Drawn"})) {
        result.mode = Mode::Drawn;
        needsCause = false;
    } else {
        result.reasons.append(QStringLiteral("mode:") + (validMode.isEmpty() ? QStringLiteral("(none)") : validMode));
    }
    if (result.mode != Mode::Entered && result.mode != Mode::Dying && !origin.isEmpty()) {
        result.reasons.append(QStringLiteral("param:Origin"));
    }
    if (result.mode != Mode::Entered && result.mode != Mode::Dying && !destination.isEmpty()) {
        result.reasons.append(QStringLiteral("param:Destination"));
    }

    const QString card = ability.param(QStringLiteral("ValidCard")).trimmed();
    const QString cause = ability.param(QStringLiteral("ValidCause")).trimmed();
    result.validCard = ValidSelector::parse(card);
    result.validCause = ValidSelector::parse(cause);
    if (card.isEmpty() || !result.validCard.isSupported()) {
        result.reasons.append(QStringLiteral("valid:ValidCard.") + card);
    }
    if (needsCause ? (cause.isEmpty() || !result.validCause.isSupported()) : !cause.isEmpty()) {
        result.reasons.append(QStringLiteral("valid:ValidCause.") + cause);
    }
    return result;
}

} // namespace rules
