#include "replacement_spec.h"

#include <QHash>

namespace rules
{

const QSet<QString> &ReplacementSpec::inertEvents()
{
    static const QSet<QString> events = {"Counter",  "ProduceMana", "LoseMana",  "GameLoss",
                                         "GameWin",  "BeginPhase",  "BeginTurn"};
    return events;
}

ReplacementSpec ReplacementSpec::parse(const CardFace &, const ScriptAbility &line)
{
    ReplacementSpec spec;
    if (!line.isValid()) {
        spec.event = QStringLiteral("?");
        spec.label = spec.event;
        return spec;
    }
    spec.event = line.api;
    spec.label = line.api;

    if (inertEvents().contains(line.api)) {
        spec.kind = Inert;
        return spec;
    }

    static const QHash<QString, int> eventBits = {
        {"Moved", MoveEvent},        {"Destroy", MoveEvent},         {"Discard", MoveEvent},
        {"DamageDone", DamageEvent}, {"GainLife", LifeGainEvent},    {"LifeReduced", LifeLossEvent},
        {"LoseLife", LifeLossEvent}, {"Draw", DrawEvent},            {"DrawCards", DrawEvent},
        {"AddCounter", AddCounterEvent}, {"CreateToken", CreateTokenEvent},
    };
    spec.events = eventBits.value(line.api, 0);

    const QString subject = line.param(line.api == QLatin1String("DamageDone") ? QStringLiteral("ValidTarget")
                                                                               : QStringLiteral("ValidCard"))
                                .trimmed();
    spec.selfOnly = subject == QLatin1String("Card.Self");

    // Nothing is applied yet, so every line is Unsupported; the label says what would be needed.
    const QString with = line.param(QStringLiteral("ReplaceWith")).trimmed();
    if (!with.isEmpty()) {
        spec.label += QLatin1Char('.') + with;
    } else if (line.has(QStringLiteral("Prevent"))) {
        spec.label += QStringLiteral(".Prevent");
    }
    return spec;
}

} // namespace rules
