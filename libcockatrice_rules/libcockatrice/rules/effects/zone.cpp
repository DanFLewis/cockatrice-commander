// ChangeZone: the support side. The resolve side is game/effects/zone_handler.cpp in the network library.
// One targeted card moves out of the battlefield (to the graveyard, exile, hand or library: what the resolver
// always did) or out of a graveyard (to exile, hand, library or the battlefield: ZONE-S2). Hand, library and exile
// origins, several cards (`ChangeNum$` above 1) and untargeted moves stay manual. Exception (ZONE-S4): an untargeted
// move out of the caster's own hand to the battlefield or the top or bottom of their library, one card picked by the
// caster from the cards matching `ChangeType$`.

#include "../effect_registry.h"
#include "../target_spec.h"
#include "../valid_selector.h"

#include <QSet>

namespace rules
{

namespace
{

/// The untargeted hand-origin move: one card of the caster's hand, picked by the caster, to the battlefield or the
/// library (top or bottom). `Optional$ You` and `Mandatory$` only decide whether the caster may decline.
QStringList checkChangeZoneFromHand(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Origin",   "Destination", "LibraryPosition", "ChangeNum",
                                          "ChangeType", "Mandatory", "Tapped"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (ability.param(QStringLiteral("Optional")).trimmed() == QLatin1String("You")) {
        reasons.removeAll(QStringLiteral("param:ChangeZone.Optional"));
    }
    if (ability.has(QStringLiteral("ChangeNum"))) {
        bool ok = false;
        const int n = ability.param(QStringLiteral("ChangeNum")).trimmed().toInt(&ok);
        if (!ok || n != 1) {
            reasons.append(QStringLiteral("zone:ChangeZone.ChangeNum"));
        }
    }
    if (ability.has(QStringLiteral("ChangeType"))) {
        for (const QString &part : ValidSelector::parse(ability.param(QStringLiteral("ChangeType"))).unsupported) {
            reasons.append(QStringLiteral("valid:") + part);
        }
    }
    const QString destination = ability.param(QStringLiteral("Destination"), QStringLiteral("(none)")).trimmed();
    if (destination != QLatin1String("Battlefield") && destination != QLatin1String("Library")) {
        reasons.append(QStringLiteral("zone:ChangeZone.Destination.") + destination);
    }
    const QString tapped = ability.param(QStringLiteral("Tapped"), QStringLiteral("False")).trimmed();
    if ((tapped != QLatin1String("True") && tapped != QLatin1String("False")) ||
        (tapped == QLatin1String("True") && destination != QLatin1String("Battlefield"))) {
        reasons.append(QStringLiteral("param:ChangeZone.Tapped"));
    }
    return reasons;
}

/// FLOW-R1: every card remembered earlier in the same resolve moves out of a graveyard or exile. Which cards were
/// remembered is the resolver's to know; a link whose remembering comes from another resolve is refused there.
QStringList checkChangeZoneRemembered(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Origin", "Destination", "LibraryPosition", "Defined", "Tapped"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    reasons.removeAll(QStringLiteral("defined:ChangeZone.Remembered")); // read here
    const QString origin = ability.param(QStringLiteral("Origin"), QStringLiteral("(none)")).trimmed();
    const QString destination = ability.param(QStringLiteral("Destination"), QStringLiteral("(none)")).trimmed();
    static const QSet<QString> origins = {"Graveyard", "Exile"};
    static const QSet<QString> destinations = {"Battlefield", "Hand", "Graveyard", "Exile", "Library"};
    if (!origins.contains(origin)) {
        reasons.append(QStringLiteral("zone:ChangeZone.Origin.") + origin);
    }
    if (!destinations.contains(destination) || destination == origin) {
        reasons.append(QStringLiteral("zone:ChangeZone.Destination.") + destination);
    }
    const QString tapped = ability.param(QStringLiteral("Tapped"), QStringLiteral("False")).trimmed();
    if ((tapped != QLatin1String("True") && tapped != QLatin1String("False")) ||
        (tapped == QLatin1String("True") && destination != QLatin1String("Battlefield"))) {
        reasons.append(QStringLiteral("param:ChangeZone.Tapped"));
    }
    return reasons;
}

/// DEFINED-S1: the move names its card with `Defined$` (Self, Targeted, Enchanted, Equipped; defined_spec.h) instead of
/// an arrow of its own. The card moves out of the battlefield or a graveyard, as for a targeted move.
QStringList checkChangeZoneDefined(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Origin", "Destination", "LibraryPosition", "Defined", "Tapped", "RememberChanged"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    const QString origin = ability.param(QStringLiteral("Origin"), QStringLiteral("(none)")).trimmed();
    const QString destination = ability.param(QStringLiteral("Destination"), QStringLiteral("(none)")).trimmed();
    static const QSet<QString> fromBattlefield = {"Graveyard", "Exile", "Hand", "Library"};
    static const QSet<QString> fromGraveyard = {"Exile", "Hand", "Library", "Battlefield"};
    if (origin == QLatin1String("Battlefield")) {
        if (!fromBattlefield.contains(destination)) {
            reasons.append(QStringLiteral("zone:ChangeZone.Destination.") + destination);
        }
    } else if (origin == QLatin1String("Graveyard")) {
        if (!fromGraveyard.contains(destination)) {
            reasons.append(QStringLiteral("zone:ChangeZone.Destination.") + destination);
        }
    } else {
        reasons.append(QStringLiteral("zone:ChangeZone.Origin.") + origin);
    }
    const QString tapped = ability.param(QStringLiteral("Tapped"), QStringLiteral("False")).trimmed();
    if ((tapped != QLatin1String("True") && tapped != QLatin1String("False")) ||
        (tapped == QLatin1String("True") && destination != QLatin1String("Battlefield"))) {
        reasons.append(QStringLiteral("param:ChangeZone.Tapped"));
    }
    return reasons;
}

QStringList checkChangeZone(const ScriptAbility &ability, bool playerChosen)
{
    if (!ability.has(QStringLiteral("ValidTgts")) && ability.has(QStringLiteral("Defined")) &&
        ability.param(QStringLiteral("Defined")).trimmed() != QLatin1String("Remembered")) {
        return checkChangeZoneDefined(ability, playerChosen);
    }
    if (!ability.has(QStringLiteral("ValidTgts")) &&
        ability.param(QStringLiteral("Defined")).trimmed() == QLatin1String("Remembered")) {
        return checkChangeZoneRemembered(ability, playerChosen);
    }
    if (!ability.has(QStringLiteral("ValidTgts")) &&
        ability.param(QStringLiteral("Origin")).trimmed() == QLatin1String("Hand")) {
        return checkChangeZoneFromHand(ability, playerChosen);
    }
    if (!ability.has(QStringLiteral("ValidTgts")) && !ability.has(QStringLiteral("Defined")) &&
        ability.param(QStringLiteral("Origin")).trimmed() == QLatin1String("Library")) {
        return checkChangeZoneFromLibrary(ability, playerChosen);
    }
    static const QSet<QString> allowed = {"ValidTgts", "Origin",    "Destination", "LibraryPosition",
                                          "TargetMin", "TargetMax", "ChangeNum", "RememberChanged"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (!ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:none"));
    } else if (TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
        reasons.append(QStringLiteral("valid:Player"));
    }
    if (ability.has(QStringLiteral("ChangeNum"))) {
        bool ok = false;
        const int n = ability.param(QStringLiteral("ChangeNum")).trimmed().toInt(&ok);
        if (!ok || n != 1) {
            reasons.append(QStringLiteral("zone:ChangeZone.ChangeNum"));
        }
    }
    const QString origin = ability.param(QStringLiteral("Origin"), QStringLiteral("(none)")).trimmed();
    const QString destination = ability.param(QStringLiteral("Destination"), QStringLiteral("(none)")).trimmed();
    static const QSet<QString> fromBattlefield = {"Graveyard", "Exile", "Hand", "Library"};
    static const QSet<QString> fromGraveyard = {"Exile", "Hand", "Library", "Battlefield"};
    if (origin == QLatin1String("Battlefield")) {
        if (!fromBattlefield.contains(destination)) {
            reasons.append(QStringLiteral("zone:ChangeZone.Destination.") + destination);
        }
    } else if (origin == QLatin1String("Graveyard")) {
        if (!fromGraveyard.contains(destination)) {
            reasons.append(QStringLiteral("zone:ChangeZone.Destination.") + destination);
        }
    } else {
        reasons.append(QStringLiteral("zone:ChangeZone.Origin.") + origin);
        if (!fromBattlefield.contains(destination)) {
            reasons.append(QStringLiteral("zone:ChangeZone.Destination.") + destination);
        }
    }
    return reasons;
}

} // namespace

void registerZoneChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkChangeZone;
    check.changesHand = true;
    check.changesBoard = true;
    registry.add(QStringLiteral("ChangeZone"), check);
}

} // namespace rules
