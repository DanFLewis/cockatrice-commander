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
    spec.validCard = subject;
    // `Card.Self+kicked` and the like still only concern the card carrying the line.
    spec.selfOnly = subject == QLatin1String("Card.Self") || subject.startsWith(QLatin1String("Card.Self+"));
    if (line.api == QLatin1String("Moved")) {
        auto zones = [&](const QString &key) {
            QStringList list;
            for (const QString &z : line.param(key).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
                list.append(z.trimmed());
            }
            return list;
        };
        spec.origins = zones(QStringLiteral("Origin"));
        spec.destinations = zones(QStringLiteral("Destination"));
    }

    // Nothing is applied yet, so every line is Unsupported; the label says what would be needed.
    const QString with = line.param(QStringLiteral("ReplaceWith")).trimmed();
    if (!with.isEmpty()) {
        spec.label += QLatin1Char('.') + with;
    } else if (line.has(QStringLiteral("Prevent"))) {
        spec.label += QStringLiteral(".Prevent");
    }
    return spec;
}

bool ReplacementSpec::matchesMove(const QString &origin, const QString &destination) const
{
    if (event != QLatin1String("Moved")) {
        return true;
    }
    auto ok = [](const QStringList &wanted, const QString &actual) {
        return wanted.isEmpty() || actual.isEmpty() || wanted.contains(actual) || wanted.contains(QStringLiteral("Any"));
    };
    return ok(origins, origin) && ok(destinations, destination);
}

} // namespace rules
