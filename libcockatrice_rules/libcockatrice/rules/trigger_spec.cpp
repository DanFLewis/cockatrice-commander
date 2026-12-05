#include "trigger_spec.h"

#include "script_support.h"

#include <QRegularExpression>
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
    static const QSet<QString> known = {"Destination", "ValidCard", "Origin", "Execute", "OptionalDecider", "TriggerZones"};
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
    spec.validCard = ValidSelector::parse(valid);
    // The attachment props are about the source of an effect, not the card that moved, so they mean nothing here.
    static const QRegularExpression attachment(QStringLiteral("EquippedBy|EnchantedBy|AttachedBy"));
    if (valid.isEmpty() || !spec.validCard.isSupported() || attachment.match(valid).hasMatch()) {
        spec.unsupported.append(QStringLiteral("trigger-valid:") + (valid.isEmpty() ? QStringLiteral("(none)") : valid));
    }
    // Watchers sit on the battlefield. A card's own trigger names no zone; any other zone is for a later slice.
    const QString zones = trigger.param(QStringLiteral("TriggerZones")).trimmed();
    if (!zones.isEmpty() && zones != QLatin1String("Battlefield")) {
        spec.unsupported.append(QStringLiteral("trigger-zone:TriggerZones.") + zones);
    }
    if (trigger.has(QStringLiteral("OptionalDecider")) &&
        trigger.param(QStringLiteral("OptionalDecider")).trimmed() != QLatin1String("You")) {
        spec.unsupported.append(QStringLiteral("trigger-param:ChangesZone.OptionalDecider"));
    }
    return spec;
}

} // namespace rules
