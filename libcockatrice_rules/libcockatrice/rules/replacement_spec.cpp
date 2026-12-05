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

/// Describes `Event$ Moved | Destination$ Graveyard` lines whose ReplaceWith$ SVar is a
/// `DB$ ChangeZone | Defined$ ReplacedCard` with a fixed destination. Description only.
ReplacementSpec::Redirect parseRedirect(const CardFace &face, const ScriptAbility &r)
{
    ReplacementSpec::Redirect out;
    if (r.api != QLatin1String("Moved") || r.param(QStringLiteral("Destination")).trimmed() != QLatin1String("Graveyard")) {
        return out;
    }
    const QString body = face.svars.value(r.param(QStringLiteral("ReplaceWith")).trimmed());
    if (body.isEmpty()) {
        return out;
    }
    const ScriptAbility change = ScriptAbility::parse(body);
    const QString dest = change.param(QStringLiteral("Destination")).trimmed();
    if (!change.isValid() || change.kind != QLatin1String("DB") || change.api != QLatin1String("ChangeZone") ||
        change.param(QStringLiteral("Defined")).trimmed() != QLatin1String("ReplacedCard") || dest.isEmpty()) {
        return out;
    }
    out.present = true;
    out.newDestination = dest;

    static const QSet<QString> lineKeys = {"Event", "ValidCard", "Destination", "Origin", "ReplaceWith", "ReplacementResult"};
    for (const auto &[key, value] : r.params) {
        if (key == QLatin1String("ActiveZones") && value.trimmed() == QLatin1String("Battlefield")) {
            continue; // the normal case for a permanent's own replacement effect
        }
        if (!lineKeys.contains(key) && !isIgnoredParam(key)) {
            out.reasons.append(QStringLiteral("param.") + key);
        }
    }
    if (r.param(QStringLiteral("ReplacementResult"), QStringLiteral("Updated")).trimmed() != QLatin1String("Updated")) {
        out.reasons.append(QStringLiteral("param.ReplacementResult"));
    }
    static const QSet<QString> bodyKeys = {"Defined", "Destination", "Origin", "Hidden", "LibraryPosition"};
    for (const auto &[key, value] : change.params) {
        if (!bodyKeys.contains(key) && !isIgnoredParam(key)) {
            out.reasons.append(QStringLiteral("body.") + key);
        }
    }
    if (dest != QLatin1String("Exile") && dest != QLatin1String("Hand") && dest != QLatin1String("Library")) {
        out.reasons.append(QStringLiteral("destination.") + dest);
    }
    if (dest == QLatin1String("Library")) {
        bool ok = false;
        const int pos = change.param(QStringLiteral("LibraryPosition"), QStringLiteral("0")).trimmed().toInt(&ok);
        if (ok && (pos == 0 || pos == -1)) {
            out.libraryPosition = pos;
        } else {
            out.reasons.append(QStringLiteral("body.LibraryPosition"));
        }
    } else if (change.has(QStringLiteral("LibraryPosition"))) {
        out.reasons.append(QStringLiteral("body.LibraryPosition"));
    }

    const QString subject = r.param(QStringLiteral("ValidCard")).trimmed();
    if (subject == QLatin1String("Card.Self")) {
        out.selfOnly = true;
    } else if (subject.isEmpty()) {
        out.reasons.append(QStringLiteral("valid:missing"));
    } else {
        out.validCard = ValidSelector::parse(subject);
        for (const QString &part : out.validCard.unsupported) {
            out.reasons.append(QStringLiteral("valid:") + part);
        }
        for (const QString &alt : subject.split(QLatin1Char(','))) {
            const int dot = alt.indexOf(QLatin1Char('.'));
            if (dot >= 0 && alt.mid(dot + 1).split(QLatin1Char('+')).contains(QStringLiteral("OppOwn"))) {
                out.ownerFilterOpponent = true;
            }
        }
    }
    return out;
}
} // namespace

/// `Event$ DamageDone | Prevent$ True` with filters the selector code reads.
static ReplacementSpec::Prevention parsePrevention(const ScriptAbility &r)
{
    ReplacementSpec::Prevention out;
    if (r.kind != QLatin1String("Event") || r.api != QLatin1String("DamageDone") ||
        r.param(QStringLiteral("Prevent")).trimmed() != QLatin1String("True") || r.has(QStringLiteral("ReplaceWith"))) {
        return out;
    }
    out.present = true;
    static const QSet<QString> keys = {"Event", "Prevent", "IsCombat", "ActiveZones", "ValidSource", "ValidTarget",
                                       "Description", "Secondary"};
    for (const auto &[key, value] : r.params) {
        if (!keys.contains(key)) {
            out.reasons.append(QStringLiteral("prevent:") + key);
        }
    }
    const QString zones = r.param(QStringLiteral("ActiveZones")).trimmed();
    if (!zones.isEmpty() && zones != QLatin1String("Command")) {
        out.reasons.append(QStringLiteral("prevent:ActiveZones"));
    }
    const QString isCombat = r.param(QStringLiteral("IsCombat")).trimmed();
    if (isCombat == QLatin1String("True")) {
        out.combatOnly = true;
    } else if (!isCombat.isEmpty()) {
        out.reasons.append(QStringLiteral("prevent:IsCombat"));
    }
    const QString source = r.param(QStringLiteral("ValidSource")).trimmed();
    if (!source.isEmpty()) {
        out.anySource = false;
        out.source = ValidSelector::parse(source);
        if (!out.source.isSupported() || source.contains(QLatin1String("Remembered")) || source.contains(QLatin1String("Chosen")) ||
            source.contains(QLatin1String("Self")) || source.contains(QLatin1String("EffectSource")) ||
            source.contains(QLatin1String("Player")) || source.contains(QLatin1String("You"))) {
            out.reasons.append(QStringLiteral("prevent:ValidSource"));
        }
    }
    const QString target = r.param(QStringLiteral("ValidTarget")).trimmed();
    if (!target.isEmpty()) {
        out.anyTarget = false;
        QStringList cards;
        for (const QString &raw : target.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString alt = raw.trimmed();
            if (alt == QLatin1String("You")) {
                out.targetYou = true;
            } else if (alt == QLatin1String("Player")) {
                out.targetPlayer = true;
            } else if (alt == QLatin1String("Opponent")) {
                out.targetOpponent = true;
            } else if (alt.startsWith(QLatin1String("Player.")) || alt.startsWith(QLatin1String("Opponent.")) ||
                       alt.contains(QLatin1String("Remembered")) || alt.contains(QLatin1String("Chosen")) ||
                       alt.contains(QLatin1String("Self")) || alt.contains(QLatin1String("EffectSource"))) {
                out.reasons.append(QStringLiteral("prevent:ValidTarget"));
            } else {
                cards.append(alt);
            }
        }
        if (!cards.isEmpty()) {
            out.hasTargetCard = true;
            out.targetCard = ValidSelector::parse(cards.join(QLatin1Char(',')));
            if (!out.targetCard.isSupported()) {
                out.reasons.append(QStringLiteral("prevent:ValidTarget"));
            }
        }
    }
    out.reasons.removeDuplicates();
    return out;
}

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

    spec.prevention = parsePrevention(line);

    // A supported redirect is applied by the server's replacement layer; the others stay Unsupported.
    spec.redirect = parseRedirect(face, line);
    if (spec.redirect.supported()) {
        spec.kind = GraveyardRedirect;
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
