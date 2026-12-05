#include "replacement_spec.h"

#include "script_support.h"

#include <QHash>

namespace rules
{

const QSet<QString> &ReplacementSpec::inertEvents()
{
    static const QSet<QString> events = {"Counter",  "ProduceMana", "LoseMana",  "GameLoss",
                                         "GameWin",  "BeginPhase",  "BeginTurn"};
    return events;
}

namespace
{
bool onlyKeys(const ScriptAbility &a, const QSet<QString> &allowed)
{
    for (const auto &[key, value] : a.params) {
        if (!allowed.contains(key) && !isIgnoredParam(key)) {
            return false;
        }
    }
    return true;
}

/// Self enters-tapped and self doesn't-untap. Every key must be understood (or ignored); conditions
/// (`ConditionPresent$`, `UnlessCost$`, `ActiveZones$`, ...), sub-abilities and other ReplaceWith
/// bodies are not these kinds.
ReplacementSpec::Kind classifyApplied(const CardFace &face, const ScriptAbility &r)
{
    if (r.kind != QLatin1String("Event") || r.param(QStringLiteral("ValidCard")).trimmed() != QLatin1String("Card.Self")) {
        return ReplacementSpec::Unsupported;
    }
    if (r.api == QLatin1String("Untap")) {
        static const QSet<QString> keys = {"ValidCard", "ValidStepTurnToController", "Layer"};
        if (onlyKeys(r, keys) && r.param(QStringLiteral("ValidStepTurnToController")).trimmed() == QLatin1String("You") &&
            r.param(QStringLiteral("Layer")).trimmed() == QLatin1String("CantHappen")) {
            return ReplacementSpec::SelfDoesntUntap;
        }
        return ReplacementSpec::Unsupported;
    }
    if (r.api != QLatin1String("Moved")) {
        return ReplacementSpec::Unsupported;
    }
    static const QSet<QString> keys = {"ValidCard", "Destination", "ReplacementResult", "ReplaceWith"};
    const QString result = r.param(QStringLiteral("ReplacementResult"), QStringLiteral("Updated")).trimmed();
    const QString body = face.svars.value(r.param(QStringLiteral("ReplaceWith")).trimmed());
    if (!onlyKeys(r, keys) || r.param(QStringLiteral("Destination")).trimmed() != QLatin1String("Battlefield") ||
        result != QLatin1String("Updated") || body.isEmpty()) {
        return ReplacementSpec::Unsupported;
    }
    const ScriptAbility tap = ScriptAbility::parse(body);
    static const QSet<QString> tapKeys = {"Defined", "ETB"};
    const QString defined = tap.param(QStringLiteral("Defined"), QStringLiteral("Self")).trimmed();
    if (tap.isValid() && tap.kind == QLatin1String("DB") && tap.api == QLatin1String("Tap") && onlyKeys(tap, tapKeys) &&
        tap.param(QStringLiteral("ETB")).trimmed() == QLatin1String("True") &&
        (defined == QLatin1String("Self") || defined == QLatin1String("ReplacedCard"))) {
        return ReplacementSpec::SelfEntersTapped;
    }
    return ReplacementSpec::Unsupported;
}
} // namespace

ReplacementSpec ReplacementSpec::parse(const CardFace &face, const ScriptAbility &line)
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

    spec.kind = classifyApplied(face, line);
    if (spec.isApplied()) {
        return spec;
    }

    // Anything else is Unsupported; the label says what would be needed.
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
