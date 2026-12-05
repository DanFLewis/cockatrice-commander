#include "trigger_spec.h"

#include "script_support.h"

#include <QSet>

namespace rules
{

TriggerSpec TriggerSpec::parse(const ScriptAbility &trigger)
{
    TriggerSpec spec;
    if (!trigger.isValid()) {
        spec.mode = QStringLiteral("(unparsed)");
        spec.unsupported.append(QStringLiteral("unparsed"));
        return spec;
    }
    spec.mode = trigger.api;
    if (trigger.api != QLatin1String("ChangesZone")) {
        spec.unsupported.append(QStringLiteral("trigger:") + trigger.api);
        return spec;
    }
    static const QSet<QString> known = {"Destination", "ValidCard", "Origin", "Execute", "OptionalDecider"};
    for (const auto &[key, value] : trigger.params) {
        if (isIgnoredParam(key) || key == QLatin1String("Secondary")) {
            continue;
        }
        if (!known.contains(key)) {
            spec.unsupported.append(QStringLiteral("trigger-param:ChangesZone.") + key);
        }
    }
    const QString destination = trigger.param(QStringLiteral("Destination")).trimmed();
    const QString origin = trigger.param(QStringLiteral("Origin"), QStringLiteral("Any")).trimmed();
    if (destination == QLatin1String("Battlefield")) {
        spec.event = Event::Entered;
        if (origin != QLatin1String("Any")) {
            spec.unsupported.append(QStringLiteral("trigger-zone:Origin.") + origin);
        }
    } else if (destination == QLatin1String("Graveyard") && origin == QLatin1String("Battlefield")) {
        spec.event = Event::Dies;
    } else if (destination == QLatin1String("Graveyard")) {
        spec.unsupported.append(QStringLiteral("trigger-zone:Origin.") + origin);
    } else {
        spec.unsupported.append(QStringLiteral("trigger-zone:Destination.") +
                                (destination.isEmpty() ? QStringLiteral("(none)") : destination));
        if (origin != QLatin1String("Any")) {
            spec.unsupported.append(QStringLiteral("trigger-zone:Origin.") + origin);
        }
    }
    const QString valid = trigger.param(QStringLiteral("ValidCard")).trimmed();
    spec.selfOnly = valid == QLatin1String("Card.Self");
    if (!spec.selfOnly) {
        spec.unsupported.append(QStringLiteral("trigger-valid:") + (valid.isEmpty() ? QStringLiteral("(none)") : valid));
    }
    if (trigger.has(QStringLiteral("OptionalDecider")) &&
        trigger.param(QStringLiteral("OptionalDecider")).trimmed() != QLatin1String("You")) {
        spec.unsupported.append(QStringLiteral("trigger-param:ChangesZone.OptionalDecider"));
    }
    return spec;
}

} // namespace rules
