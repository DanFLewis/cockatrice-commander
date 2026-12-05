// A library search: the support side. The resolve side is game/effects/library_search_handler.cpp in the network
// library. An untargeted `ChangeZone` with `Origin$ Library` is the caster searching their own library: they pick
// one card privately among those matching `ChangeType$` (or none, since failing to find is always allowed), it goes
// to the battlefield (`Tapped$` honoured) or the hand (shown when `Reveal$ True`), and the library is shuffled.
// ZONE-S3: `Hidden$ True` and `Mandatory$` are read, `ChangeNum$` may be several cards (an integer, or an SVar / `Count$`
// amount worked out at resolve: "up to", since failing to find is allowed) and the destinations include the graveyard
// and exile. Searching another player's library (`Defined$`, `DefinedPlayer$`), other destinations and
// `Shuffle$ False` (a later link shuffles) stay manual and report `zone:` / `param:` reasons.

#include "../effect_registry.h"
#include "../count_expr.h"
#include "../valid_selector.h"

#include <QSet>

namespace rules
{

QStringList checkChangeNum(const ScriptAbility &ability, const QMap<QString, QString> *svars)
{
    QStringList reasons;
    if (!ability.has(QStringLiteral("ChangeNum"))) {
        return reasons;
    }
    const QString text = ability.param(QStringLiteral("ChangeNum")).trimmed();
    bool ok = false;
    const int n = text.toInt(&ok);
    if (ok) {
        if (n < 1) {
            reasons.append(QStringLiteral("zone:ChangeZone.ChangeNum"));
        }
        return reasons;
    }
    // X and `Count$...` amounts: worked out from the board when the effect resolves (effectsupport::amountOf).
    const CountExpr expr = svars ? CountExpr::parseAmount(text, *svars) : CountExpr();
    if (!svars || !expr.isSupported() || expr.usesTarget()) {
        reasons.append(QStringLiteral("expr:ChangeZone.ChangeNum"));
    }
    return reasons;
}

QStringList checkChangeZoneFromLibrary(const ScriptAbility &ability, bool playerChosen,
                                       const QMap<QString, QString> *svars)
{
    static const QSet<QString> allowed = {"Origin",      "Destination", "ChangeType",         "ChangeNum",
                                          "Tapped",      "Reveal",      "Shuffle",            "ShuffleNonMandatory",
                                          "Hidden",      "Mandatory",   "SelectPrompt",       "ChangeTypeDesc",
                                          "DefinedPlayer"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    reasons.append(checkChangeNum(ability, svars));
    if (ability.has(QStringLiteral("DefinedPlayer"))) {
        const QString who = ability.param(QStringLiteral("DefinedPlayer")).trimmed();
        if (who != QLatin1String("You") && who != QLatin1String("TargetedController")) {
            reasons.append(QStringLiteral("param:ChangeZone.DefinedPlayer"));
        }
    }
    if (ability.has(QStringLiteral("ShuffleNonMandatory"))) {
        const QString val = ability.param(QStringLiteral("ShuffleNonMandatory")).trimmed();
        if (val != QLatin1String("True") && val != QLatin1String("False")) {
            reasons.append(QStringLiteral("param:ChangeZone.ShuffleNonMandatory"));
        }
    }
    if (ability.has(QStringLiteral("Hidden")) && ability.param(QStringLiteral("Hidden")).trimmed() != QLatin1String("True")) {
        reasons.append(QStringLiteral("param:ChangeZone.Hidden"));
    }
    if (ability.has(QStringLiteral("ChangeType"))) {
        for (const QString &part : ValidSelector::parse(ability.param(QStringLiteral("ChangeType"))).unsupported) {
            reasons.append(QStringLiteral("valid:") + part);
        }
    }
    const QString destination = ability.param(QStringLiteral("Destination"), QStringLiteral("(none)")).trimmed();
    if (destination != QLatin1String("Battlefield") && destination != QLatin1String("Hand") &&
        destination != QLatin1String("Graveyard") && destination != QLatin1String("Exile")) {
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
