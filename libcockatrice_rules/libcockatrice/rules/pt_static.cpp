#include "pt_static.h"

#include <QSet>

#include "script_support.h"

namespace rules
{

namespace
{

bool parseAmount(const ScriptAbility &ability, const QString &key, int &amount)
{
    if (!ability.has(key)) {
        return true; // absent means no change
    }
    bool ok = false;
    amount = ability.param(key).trimmed().toInt(&ok);
    return ok;
}

} // namespace

PtStatic PtStatic::parse(const ScriptAbility &ability)
{
    PtStatic result;
    if (!ability.isValid() || ability.api != QLatin1String("Continuous")) {
        return result;
    }
    const QStringList ptKeys = {QStringLiteral("AddPower"), QStringLiteral("AddToughness"),
                                QStringLiteral("SetPower"), QStringLiteral("SetToughness")};
    bool touchesPt = false;
    for (const QString &key : ptKeys) {
        touchesPt = touchesPt || ability.has(key);
    }
    if (!touchesPt) {
        return result;
    }
    // A static that works on cards in another zone does not change what is on the battlefield.
    if (ability.has(QStringLiteral("AffectedZone")) &&
        ability.param(QStringLiteral("AffectedZone")).trimmed() != QLatin1String("Battlefield")) {
        return result;
    }

    result.kind = Unsupported;
    // A characteristic-defining static only ever defines its own card, whether or not the server can
    // evaluate it. Without an Affected$ any other static can't say which cards it changes, so assume all.
    const bool defining = ability.param(QStringLiteral("CharacteristicDefining")).trimmed() == QLatin1String("True");
    result.affected = ValidSelector::parse(defining ? QStringLiteral("Card.Self")
                                           : ability.has(QStringLiteral("Affected"))
                                               ? ability.param(QStringLiteral("Affected"))
                                               : QStringLiteral("Card"));
    static const QSet<QString> allowed = {"Affected", "AddPower", "AddToughness", "AffectedZone"};
    for (const auto &[key, value] : ability.params) {
        if (!isIgnoredParam(key) && !allowed.contains(key)) {
            return result;
        }
    }
    if (!ability.has(QStringLiteral("Affected"))) {
        return result;
    }
    int power = 0;
    int toughness = 0;
    if (!result.affected.isSupported() || !parseAmount(ability, QStringLiteral("AddPower"), power) ||
        !parseAmount(ability, QStringLiteral("AddToughness"), toughness)) {
        return result;
    }
    result.kind = Additive;
    result.power = power;
    result.toughness = toughness;
    return result;
}

} // namespace rules
