// ChangeZoneAll and SacrificeAll: the support side. The resolve side is game/effects/zone_all_handler.cpp in the
// network library.

#include "../count_expr.h"
#include "../effect_registry.h"
#include "../target_spec.h"
#include "../valid_selector.h"
#include "../zone_move_spec.h"

namespace rules
{

namespace
{

/// VALID-SELECTOR-EXT: `cmcLEX` style tests read SVar X; the resolver evaluates it, so they are supported when the
/// script's X is an expression the server can compute.
bool selectorXReadable(const QMap<QString, QString> *svars)
{
    return svars && svars->contains(QStringLiteral("X")) && CountExpr::parseAmount(QStringLiteral("X"), *svars).isSupported();
}

/// ChangeZoneAll from the battlefield or one graveyard to the battlefield, a graveyard, exile or hand, chosen
/// by ChangeType$ at resolve. Hand and library origins, library destinations (hidden, ordered), Tapped$,
/// GainControl$, Defined$ and ChangeNum$ keep the link manual.
/// STAPLES-1: `ValidTgts$ Player` / `Opponent` with a graveyard origin acts on the targeted player's graveyard only
/// (Bojuka Bog). Card targets, TargetMin$ / TargetMax$ and other origins keep the link manual.
QStringList checkChangeZoneAll(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars)
{
    static const QSet<QString> allowed = {"ChangeType", "Origin", "Destination", "GainControl", "ValidTgts"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    const ZoneMoveSpec spec = ZoneMoveSpec::parse(ability);
    for (const QString &reason : spec.unsupported) {
        // Parameters outside `allowed` were already reported as param:<api>.<key>.
        if (!reason.startsWith(QLatin1String("zone-param:"))) {
            reasons.append(reason);
        }
    }
    if (ability.has(QStringLiteral("GainControl"))) {
        const QString val = ability.param(QStringLiteral("GainControl")).trimmed();
        if ((val != QLatin1String("True") && val != QLatin1String("False")) ||
            (val == QLatin1String("True") &&
             (!spec.hasDestination || spec.destination != ZoneMoveSpec::Zone::Battlefield))) {
            reasons.append(QStringLiteral("param:ChangeZoneAll.GainControl"));
        }
    }
    if (!ability.has(QStringLiteral("ChangeType"))) {
        reasons.append(QStringLiteral("valid:ChangeZoneAll.nothing-valid"));
    } else {
        for (const QString &part : ValidSelector::parse(spec.changeType, selectorXReadable(svars)).unsupported) {
            reasons.append(QStringLiteral("valid:") + part);
        }
    }
    if (spec.origins.size() != 1 || (spec.origins.first() != ZoneMoveSpec::Zone::Battlefield &&
                                     spec.origins.first() != ZoneMoveSpec::Zone::Graveyard)) {
        reasons.append(QStringLiteral("zone:ChangeZoneAll.Origin.") +
                       ability.param(QStringLiteral("Origin"), QStringLiteral("(none)")).trimmed());
    } else if (spec.hasDestination) {
        const ZoneMoveSpec::Zone to = spec.destination;
        const bool toBattlefield = to == ZoneMoveSpec::Zone::Battlefield;
        const bool ok = to == ZoneMoveSpec::Zone::Graveyard || to == ZoneMoveSpec::Zone::Exile ||
                        to == ZoneMoveSpec::Zone::Hand || toBattlefield;
        const bool same = to == spec.origins.first();
        if (!ok || same) {
            reasons.append(QStringLiteral("zone:ChangeZoneAll.Destination.") +
                           ability.param(QStringLiteral("Destination"), QStringLiteral("(none)")).trimmed());
        }
    }
    if (ability.has(QStringLiteral("ValidTgts"))) {
        const TargetSpec target = TargetSpec::parse(ability.param(QStringLiteral("ValidTgts")));
        const bool playerOnly = target.players != TargetSpec::None && !target.hasCards && target.isSupported();
        const bool fromGraveyard = spec.origins.size() == 1 && spec.origins.first() == ZoneMoveSpec::Zone::Graveyard;
        if (!playerOnly || !fromGraveyard || ability.has(QStringLiteral("TargetMin")) ||
            ability.has(QStringLiteral("TargetMax"))) {
            reasons.append(QStringLiteral("targets:ChangeZoneAll"));
        }
    }
    return reasons;
}

/// SacrificeAll: every permanent matching ValidCards$ goes to its owner's graveyard. Controller$, Defined$ and
/// the rest keep the link manual.
QStringList checkSacrificeAll(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidCards"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (!ability.has(QStringLiteral("ValidCards"))) {
        reasons.append(QStringLiteral("valid:SacrificeAll.nothing-valid"));
    }
    if (ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:SacrificeAll"));
    }
    return reasons;
}

} // namespace

void registerZoneAllChecks(EffectRegistry &registry)
{
    EffectCheck change;
    change.check = [](const ScriptAbility &ability, bool playerChosen) { return checkChangeZoneAll(ability, playerChosen, nullptr); };
    change.checkWithSvars = checkChangeZoneAll;
    change.changesHand = true;
    change.changesBoard = true;
    registry.add(QStringLiteral("ChangeZoneAll"), change);

    EffectCheck sacrifice;
    sacrifice.check = checkSacrificeAll;
    sacrifice.changesBoard = true;
    registry.add(QStringLiteral("SacrificeAll"), sacrifice);
}

} // namespace rules
