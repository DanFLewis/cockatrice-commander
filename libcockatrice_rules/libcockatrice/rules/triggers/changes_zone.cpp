// Mode$ ChangesZone: a card entering the battlefield (Entered) or going from the battlefield to a graveyard (Dies).

#include "../script_support.h"
#include "../trigger_mode.h"

#include <QRegularExpression>
#include <QSet>

namespace rules
{

namespace
{

void parseChangesZone(const ScriptAbility &trigger, TriggerSpec &spec)
{
    static const QSet<QString> known = {"Destination", "ValidCard", "Origin", "Execute", "OptionalDecider", "TriggerZones"};
    for (const auto &param : trigger.params) {
        const QString &key = param.first;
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
        spec.event = TriggerSpec::Event::Entered;
        if (origin != QLatin1String("Any")) {
            spec.unsupported.append(QStringLiteral("trigger-zone:Origin.") + origin);
        }
    } else if (destination == QLatin1String("Graveyard") && origin == QLatin1String("Battlefield")) {
        spec.event = TriggerSpec::Event::Dies;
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
}

/// Only a clear yes offers; an unknown type or a selector the facts can't answer does not.
bool movedCardMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    return spec.validCard.matches(context.facts) == Match::Yes;
}

} // namespace

void registerChangesZoneTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("ChangesZone");
    mode.apis = {QStringLiteral("ChangesZone")};
    mode.parse = parseChangesZone;
    mode.checksChain = true;

    TriggerEventRule entered;
    entered.event = TriggerSpec::Event::Entered;
    entered.matches = movedCardMatches;
    entered.subjectIsLive = true;
    entered.defaultText = QStringLiteral("When a permanent enters.");
    mode.events.append(entered);

    TriggerEventRule dies;
    dies.event = TriggerSpec::Event::Dies;
    dies.matches = movedCardMatches;
    dies.watchesLeavers = true;
    dies.defaultText = QStringLiteral("When a permanent dies.");
    mode.events.append(dies);

    registry.add(mode);
}

} // namespace rules
