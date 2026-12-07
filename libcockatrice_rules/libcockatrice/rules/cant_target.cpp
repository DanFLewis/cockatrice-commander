#include "cant_target.h"

#include <QSet>

namespace rules
{

namespace
{
ValidSelector::PlayerWord playerWord(const QString &text)
{
    const QString t = text.trimmed();
    if (t == QLatin1String("Player.Opponent")) {
        return ValidSelector::PlayerWord::Opponent;
    }
    if (t == QLatin1String("Player.You")) {
        return ValidSelector::PlayerWord::You;
    }
    return ValidSelector::parsePlayerWord(t);
}
} // namespace

CantTargetStatic CantTargetStatic::parse(const ScriptAbility &ability)
{
    CantTargetStatic out;
    if (ability.api != QLatin1String("CantTarget")) {
        return out;
    }
    out.present = true;

    static const QSet<QString> plain = {"Mode",   "Description", "Secondary",  "EffectZone", "ValidTarget",
                                        "ValidSource", "ValidSA", "Activator", "AffectedZone"};
    static const QSet<QString> conditionKeys = {"Condition", "CheckSVar", "SVarCompare", "IsPresent", "PresentCompare",
                                                "PresentZone"};
    for (const auto &[key, value] : ability.params) {
        Q_UNUSED(value);
        if (!plain.contains(key) && !conditionKeys.contains(key)) {
            out.reasons.append(QStringLiteral("param:") + key);
        }
    }
    const QString effectZone = ability.param(QStringLiteral("EffectZone"), QStringLiteral("Battlefield")).trimmed();
    if (effectZone != QLatin1String("Battlefield")) {
        out.reasons.append(QStringLiteral("zone:") + effectZone);
    }

    // AffectedZone$
    static const QSet<QString> knownZones = {"battlefield", "graveyard", "exile", "hand"};
    for (const QString &zone : ability.param(QStringLiteral("AffectedZone"), QStringLiteral("Battlefield"))
                                   .split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        out.zones.append(zone.trimmed().toLower());
        if (!knownZones.contains(zone.trimmed().toLower())) {
            out.reasons.append(QStringLiteral("affected_zone:") + zone.trimmed());
        }
    }

    // ValidTarget$: card selectors, with bare player words split off.
    if (ability.has(QStringLiteral("ValidTarget"))) {
        QStringList cardParts;
        QSet<int> words;
        for (const QString &part : ability.param(QStringLiteral("ValidTarget")).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const auto word = playerWord(part);
            if (word != ValidSelector::PlayerWord::None) {
                words.insert(static_cast<int>(word));
            } else {
                cardParts.append(part.trimmed());
            }
        }
        if (!words.isEmpty()) {
            out.hasPlayer = true;
            out.players = words.size() > 1 ? ValidSelector::PlayerWord::Player
                                           : static_cast<ValidSelector::PlayerWord>(*words.begin());
        }
        if (!cardParts.isEmpty()) {
            out.card = ValidSelector::parse(cardParts.join(QLatin1Char(',')));
            out.hasCard = true;
            for (const QString &why : out.card.unsupported) {
                out.reasons.append(QStringLiteral("selector:") + why);
            }
        }
    } else {
        out.anyCard = true;
        out.hasCard = true;
    }

    if (ability.has(QStringLiteral("ValidSource"))) {
        out.source = ValidSelector::parse(ability.param(QStringLiteral("ValidSource")));
        out.hasSource = true;
        for (const QString &why : out.source.unsupported) {
            out.reasons.append(QStringLiteral("source:") + why);
        }
    }

    if (ability.has(QStringLiteral("ValidSA"))) {
        out.spell = out.activated = out.triggered = false;
        for (const QString &part : ability.param(QStringLiteral("ValidSA")).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString sa = part.trimmed();
            if (sa == QLatin1String("Spell")) {
                out.spell = true;
            } else if (sa == QLatin1String("Activated")) {
                out.activated = true;
            } else if (sa == QLatin1String("Triggered")) {
                out.triggered = true;
            } else {
                out.reasons.append(QStringLiteral("valid_sa:") + sa);
            }
        }
    }

    if (ability.has(QStringLiteral("Activator"))) {
        out.hasActivator = true;
        out.activator = playerWord(ability.param(QStringLiteral("Activator")));
        if (out.activator == ValidSelector::PlayerWord::None) {
            out.reasons.append(QStringLiteral("param:Activator"));
            out.activator = ValidSelector::PlayerWord::Player;
        }
    }

    out.condition = StaticCondition::parseParams(ability);
    out.reasons.append(out.condition.reasons);
    out.reasons.removeDuplicates();
    return out;
}

} // namespace rules
