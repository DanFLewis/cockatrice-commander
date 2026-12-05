// ChangeZone: the support side. The resolve side is game/effects/zone_handler.cpp in the network library.
// One targeted card moves out of the battlefield (to the graveyard, exile, hand or library: what the resolver
// always did) or out of a graveyard (to exile, hand, library or the battlefield: ZONE-S2). Hand, library and exile
// origins, several cards (`ChangeNum$` above 1) and untargeted moves stay manual.

#include "../effect_registry.h"
#include "../target_spec.h"

#include <QSet>

namespace rules
{

namespace
{

QStringList checkChangeZone(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidTgts", "Origin",    "Destination", "LibraryPosition",
                                          "TargetMin", "TargetMax", "ChangeNum"};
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
