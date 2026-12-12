#include "pt_static.h"

#include "keyword_grant.h"
#include "script_support.h"

#include <QSet>

namespace rules
{

namespace
{

/// An integer, `X` or `-X`. Records why when it can't be used.
bool parseAmount(const ScriptAbility &ability,
                 const QString &key,
                 const QMap<QString, QString> &svars,
                 PtAmount &amount,
                 QStringList &reasons,
                 bool allowAffected = false)
{
    if (!ability.has(key)) {
        return true; // absent means no change
    }
    QString text = ability.param(key).trimmed();
    bool ok = false;
    const int value = text.toInt(&ok);
    if (ok) {
        amount.constant = value;
        return true;
    }
    const bool negate = text.startsWith(QLatin1Char('-'));
    if (negate) {
        text = text.mid(1);
    }
    bool perAffected = false;
    if (text.startsWith(QLatin1String("Affected"))) {
        // Counted from each affected card, not the source. Only an additive static reads it per card, and only for
        // counts about that card (its counters, colours, mana symbols) or the permanents the static's controller sees
        // (`Count$Valid`, with "You" meaning the static's controller and "Other" excluding the affected card).
        // `Attached` would need the selector to say attached to *that* card, which it does not.
        const QString body = svars.value(text);
        static const QStringList heads = {"Count$CardCounters.", "Count$CardNumColors", "Count$ChromaSource.",
                                          "Count$Valid "};
        bool headOk = false;
        for (const QString &head : heads) {
            headOk = headOk || body.startsWith(head);
        }
        bool attached = body.contains(QLatin1String("Attached"));
        for (auto it = svars.cbegin(); it != svars.cend() && !attached; ++it) {
            if (it.key() != text && body.contains(it.key()) && it.value().contains(QLatin1String("Attached"))) {
                attached = true;
            }
        }
        if (!allowAffected || !headOk || attached) {
            reasons.append(QStringLiteral("count:") + text);
            return false;
        }
        perAffected = true;
    }
    if (!svars.contains(text)) {
        reasons.append(QStringLiteral("svar-missing:") + text);
        return false;
    }
    const CountExpr expr = CountExpr::parse(svars.value(text), svars);
    if (!expr.isSupported()) {
        reasons.append(expr.unsupported);
        return false;
    }
    amount.negate = negate;
    amount.expr = expr;
    amount.perAffected = perAffected;
    return true;
}

} // namespace

PtStatic PtStatic::parse(const ScriptAbility &ability, const QMap<QString, QString> &svars)
{
    PtStatic result;
    if (!ability.isValid() || ability.api != QLatin1String("Continuous")) {
        return result;
    }
    const QStringList ptKeys = {QStringLiteral("AddPower"), QStringLiteral("AddToughness"), QStringLiteral("SetPower"),
                                QStringLiteral("SetToughness")};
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
    result.defining = ability.param(QStringLiteral("CharacteristicDefining")).trimmed() == QLatin1String("True");
    // `AffectedDefined$ Self` alone means the same as `Affected$ Card.Self`; any other use is unsupported.
    // `Enchanted` / `Equipped` mean the card the source is attached to (see continuousAffectedSelector).
    const bool hasDefined = ability.has(QStringLiteral("AffectedDefined"));
    QStringList definedWhy;
    const QString definedSelector =
        hasDefined && !result.defining ? continuousAffectedSelector(ability, definedWhy) : QString();
    result.affected =
        ValidSelector::parse(result.defining                           ? QStringLiteral("Card.Self")
                             : hasDefined                              ? definedSelector
                             : ability.has(QStringLiteral("Affected")) ? ability.param(QStringLiteral("Affected"))
                                                                       : QStringLiteral("Card"));
    // CanBlock*, AddType, Add{Ability,Trigger}: other readers. Gate keys are StaticCondition's.
    static const QSet<QString> additiveKeys = {
        "Affected",       "AffectedDefined", "AddPower", "AddToughness", "AddKeyword", "AffectedZone", "AddType",
        "CanBlockAmount", "CanBlockAny",     "Station",  "AddAbility",   "AddTrigger", "AddSVar",
        "EffectZone"};
    static const QSet<QString> definingKeys = {"CharacteristicDefining", "EffectZone", "Affected", "SetPower",
                                               "SetToughness"};
    // SET-PT-STATION: a non-defining SetPower$/SetToughness$ sets the base P/T of the cards it affects (layer 7b). It
    // can't also add (AddPower$ belongs to 7c, a later sublayer of the same line) and may be gated by `Station$ N`.
    const bool sets =
        !result.defining && (ability.has(QStringLiteral("SetPower")) || ability.has(QStringLiteral("SetToughness")));
    static const QSet<QString> setKeys = {"Affected",   "AffectedDefined", "SetPower",   "SetToughness",
                                          "AddKeyword", "AffectedZone",    "AddType",    "Station",
                                          "EffectZone", "AddAbility",      "AddTrigger", "AddSVar"};
    if (sets && (ability.has(QStringLiteral("AddPower")) || ability.has(QStringLiteral("AddToughness")))) {
        return result;
    }
    const QSet<QString> &allowed = result.defining ? definingKeys : sets ? setKeys : additiveKeys;
    for (const auto &[key, value] : ability.params) {
        // STATION-ADDSTATIC: a Station line's AddStaticAbility$ is AbilityGrant's to judge.
        const bool stationGrant =
            key == QLatin1String("AddStaticAbility") && !result.defining && ability.has(QStringLiteral("Station"));
        // CDA-CONDITION: a defining static may also carry a `Condition$` gate, read the same as an additive one.
        const bool gate = StaticCondition::isGateKey(key);
        if (!isIgnoredParam(key) && !allowed.contains(key) && !gate && !stationGrant) {
            return result;
        }
    }
    if (result.defining) {
        const QString zone = ability.param(QStringLiteral("EffectZone"), QStringLiteral("All")).trimmed();
        if ((zone != QLatin1String("All") && zone != QLatin1String("Battlefield")) ||
            (ability.has(QStringLiteral("Affected")) &&
             ability.param(QStringLiteral("Affected")).trimmed() != QLatin1String("Card.Self"))) {
            return result;
        }
        // CDA-CONDITION: `Condition$ PlayerTurn | SetPower$ X ... ` and a second line with `Condition$
        // NotPlayerTurn` are how Forge writes "X/X during your turn, 2/2 otherwise"; the server reads each
        // line's gate the same way as an additive static's.
        result.condition = StaticCondition::parse(ability);
        if (result.condition.conditional) {
            result.reasons.append(result.condition.reasons);
            if (!result.condition.isSupported()) {
                return result;
            }
            const QStringList unmeasurable = result.condition.unmeasurable(svars);
            if (!unmeasurable.isEmpty()) {
                result.reasons.append(unmeasurable);
                return result;
            }
        }
        result.setsPower = ability.has(QStringLiteral("SetPower"));
        result.setsToughness = ability.has(QStringLiteral("SetToughness"));
        if (!parseAmount(ability, QStringLiteral("SetPower"), svars, result.power, result.reasons) ||
            !parseAmount(ability, QStringLiteral("SetToughness"), svars, result.toughness, result.reasons)) {
            return result;
        }
        result.kind = Cda;
        return result;
    }
    if ((hasDefined && !definedWhy.isEmpty()) || (!hasDefined && !ability.has(QStringLiteral("Affected")))) {
        return result;
    }
    result.condition = StaticCondition::parse(ability);
    if (result.condition.conditional) {
        result.reasons.append(result.condition.reasons);
        if (!result.condition.isSupported()) {
            return result;
        }
        const QStringList unmeasurable = result.condition.unmeasurable(svars);
        if (!unmeasurable.isEmpty()) {
            result.reasons.append(unmeasurable);
            return result;
        }
    }
    // EffectZone$ Battlefield is the default zone; any other zone is not evaluated here.
    if (ability.has(QStringLiteral("EffectZone")) &&
        ability.param(QStringLiteral("EffectZone")).trimmed() != QLatin1String("Battlefield")) {
        return result;
    }
    if (sets) {
        result.setsPower = ability.has(QStringLiteral("SetPower"));
        result.setsToughness = ability.has(QStringLiteral("SetToughness"));
        if (!result.affected.isSupported() ||
            !parseAmount(ability, QStringLiteral("SetPower"), svars, result.power, result.reasons) ||
            !parseAmount(ability, QStringLiteral("SetToughness"), svars, result.toughness, result.reasons)) {
            return result;
        }
        result.kind = Set;
        return result;
    }
    if (!result.affected.isSupported() ||
        !parseAmount(ability, QStringLiteral("AddPower"), svars, result.power, result.reasons, true) ||
        !parseAmount(ability, QStringLiteral("AddToughness"), svars, result.toughness, result.reasons, true)) {
        return result;
    }
    result.kind = Additive;
    return result;
}

} // namespace rules
