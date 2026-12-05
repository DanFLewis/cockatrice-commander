// A library search: the support side. The resolve side is game/effects/library_search_handler.cpp in the network
// library. An untargeted `ChangeZone` with `Origin$ Library` is the caster searching their own library: they pick
// one card privately among those matching `ChangeType$` (or none, since failing to find is always allowed), it goes
// to the battlefield (`Tapped$` honoured) or the hand (shown when `Reveal$ True`), and the library is shuffled.
// Searching another player's library (`Defined$`), several cards, `ChangeNum$` by expression, other destinations
// and `Shuffle$ False` (a later link shuffles) stay manual and report `zone:` / `param:` reasons.

#include "../effect_registry.h"
#include "../valid_selector.h"

#include <QSet>

namespace rules
{

QStringList checkChangeZoneFromLibrary(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Origin",     "Destination", "ChangeType", "ChangeNum",
                                          "Tapped",     "Reveal",      "Shuffle"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (ability.has(QStringLiteral("ChangeNum"))) {
        bool ok = false;
        const int n = ability.param(QStringLiteral("ChangeNum")).trimmed().toInt(&ok);
        if (!ok) {
            reasons.append(QStringLiteral("expr:ChangeZone.ChangeNum")); // by expression: after AMT-S1
        } else if (n != 1) {
            reasons.append(QStringLiteral("zone:ChangeZone.ChangeNum"));
        }
    }
    if (ability.has(QStringLiteral("ChangeType"))) {
        for (const QString &part : ValidSelector::parse(ability.param(QStringLiteral("ChangeType"))).unsupported) {
            reasons.append(QStringLiteral("valid:") + part);
        }
    }
    const QString destination = ability.param(QStringLiteral("Destination"), QStringLiteral("(none)")).trimmed();
    if (destination != QLatin1String("Battlefield") && destination != QLatin1String("Hand")) {
        reasons.append(QStringLiteral("zone:ChangeZone.Destination.") + destination);
    }
    for (const QString &key : {QStringLiteral("Tapped"), QStringLiteral("Reveal"), QStringLiteral("Shuffle")}) {
        if (!ability.has(key)) {
            continue;
        }
        const QString value = ability.param(key).trimmed();
        if (value != QLatin1String("True") && value != QLatin1String("False")) {
            reasons.append(QStringLiteral("param:ChangeZone.") + key);
        } else if (key == QLatin1String("Shuffle") && value == QLatin1String("False")) {
            reasons.append(QStringLiteral("zone:ChangeZone.Shuffle")); // the shuffle comes from a later link
        } else if (key == QLatin1String("Tapped") && value == QLatin1String("True") &&
                   destination != QLatin1String("Battlefield")) {
            reasons.append(QStringLiteral("param:ChangeZone.Tapped"));
        }
    }
    return reasons;
}

} // namespace rules
