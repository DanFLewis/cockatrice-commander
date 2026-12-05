#include "script_support.h"

#include "valid_selector.h"

#include <QHash>
#include <QSet>

namespace rules
{

namespace
{

/// Effect APIs the first slices implement, with the parameters each understands. Kept to the
/// build order in docs/forge-rules.md; grow it as effects land.
const QHash<QString, QSet<QString>> &supportedApis()
{
    static const QHash<QString, QSet<QString>> apis = {
        {"Draw", {"NumCards", "Defined"}},
        {"GainLife", {"LifeAmount", "Defined", "ValidTgts", "TargetMin", "TargetMax"}},
        {"LoseLife", {"LifeAmount", "Defined", "ValidTgts", "TargetMin", "TargetMax"}},
        // Regeneration is not modelled, so "can't be regenerated" changes nothing.
        {"DestroyAll", {"ValidCards", "NoRegen"}},
        {"Destroy", {"ValidTgts", "NoRegen", "TargetMin", "TargetMax"}},
        {"ChangeZone", {"ValidTgts", "Origin", "Destination", "TargetMin", "TargetMax"}},
        {"DealDamage", {"ValidTgts", "NumDmg", "TargetMin", "TargetMax"}},
        // Clears Forge's remembered/imprinted bookkeeping, which the server does not keep.
        {"Cleanup", {}},
    };
    return apis;
}

/// Parameters any ability may carry: chaining and costs. Costs are not paid or checked yet.
const QSet<QString> &commonParams()
{
    static const QSet<QString> params = {"Cost", "SubAbility"};
    return params;
}

/// Parameters whose value must be a plain integer until expressions (X, Count$...) exist.
const QSet<QString> &numericParams()
{
    static const QSet<QString> params = {"NumCards", "LifeAmount", "NumDmg", "AddPower", "AddToughness"};
    return params;
}

bool isInteger(const QString &value)
{
    bool ok = false;
    value.toInt(&ok);
    return ok;
}

/// Players a non-targeted effect may name with Defined$.
const QSet<QString> &supportedDefinedPlayers()
{
    static const QSet<QString> defined = {"You", "Player", "Player.Opponent", "Opponent"};
    return defined;
}

void checkParams(const ScriptAbility &ability, const QSet<QString> &allowed, QStringList &reasons)
{
    for (const auto &[key, value] : ability.params) {
        if (isIgnoredParam(key)) {
            continue;
        }
        if (ability.api == QLatin1String("Cleanup")) {
            continue; // every Cleanup parameter clears state the server does not keep
        }
        if (key == QLatin1String("TargetMax") && value.trimmed() != QLatin1String("1")) {
            reasons.append(QStringLiteral("targets:many"));
            continue;
        }
        if (key == QLatin1String("TargetMin") && value.trimmed() != QLatin1String("0") &&
            value.trimmed() != QLatin1String("1")) {
            reasons.append(QStringLiteral("targets:many"));
            continue;
        }
        if (key == QLatin1String("Defined") && allowed.contains(key) &&
            !supportedDefinedPlayers().contains(value.trimmed())) {
            reasons.append(QStringLiteral("defined:%1.%2").arg(ability.api, value.trimmed()));
            continue;
        }
        if (key == QLatin1String("ValidCards") && allowed.contains(key)) {
            for (const QString &part : ValidSelector::parse(value).unsupported) {
                reasons.append(QStringLiteral("valid:") + part);
            }
            continue;
        }
        if (!allowed.contains(key) && !commonParams().contains(key)) {
            reasons.append(QStringLiteral("param:%1.%2").arg(ability.api, key));
        } else if (numericParams().contains(key) && !isInteger(value)) {
            reasons.append(QStringLiteral("expr:%1.%2").arg(ability.api, key));
        }
    }
}

/// Checks one ability and everything it chains into through SubAbility$.
void checkChain(const CardFace &face, const ScriptAbility &ability, QStringList &reasons, int depth = 0)
{
    if (depth > 16) {
        reasons.append(QStringLiteral("chain:too-deep"));
        return;
    }
    if (!ability.isValid()) {
        reasons.append(QStringLiteral("unparsed"));
        return;
    }
    const auto api = supportedApis().constFind(ability.api);
    if (api == supportedApis().constEnd()) {
        reasons.append(QStringLiteral("api:") + ability.api);
    } else {
        checkParams(ability, api.value(), reasons);
    }

    const QString sub = ability.param(QStringLiteral("SubAbility"));
    if (sub.isEmpty()) {
        return;
    }
    if (!face.svars.contains(sub)) {
        reasons.append(QStringLiteral("svar-missing:") + sub);
        return;
    }
    checkChain(face, ScriptAbility::parse(face.svars.value(sub)), reasons, depth + 1);
}

void checkStatic(const ScriptAbility &ability, QStringList &reasons)
{
    if (!ability.isValid()) {
        reasons.append(QStringLiteral("unparsed"));
        return;
    }
    if (ability.api != QLatin1String("Continuous")) {
        reasons.append(QStringLiteral("static:") + ability.api);
        return;
    }
    // Additive P/T only: anything else in a continuous effect (keywords, types, setting base
    // P/T, conditions) is a different layer or needs state the server does not have yet.
    static const QSet<QString> allowed = {"Affected", "AddPower", "AddToughness"};
    for (const auto &[key, value] : ability.params) {
        if (isIgnoredParam(key)) {
            continue;
        }
        if (!allowed.contains(key)) {
            reasons.append(QStringLiteral("static-param:Continuous.") + key);
        } else if (numericParams().contains(key) && !isInteger(value)) {
            reasons.append(QStringLiteral("expr:Continuous.") + key);
        }
    }
}

} // namespace

bool isIgnoredParam(const QString &key)
{
    static const QSet<QString> ignored = {"TgtPrompt", "PrecostDesc", "CostDesc", "IsCurse", "DeckHints"};
    return key.startsWith(QLatin1String("AI")) || key.endsWith(QLatin1String("Description")) ||
           key.endsWith(QLatin1String("Desc")) ||
           ignored.contains(key);
}

FaceSupport checkSupport(const CardFace &face)
{
    FaceSupport result;

    for (const ScriptAbility &s : face.statics) {
        checkStatic(s, result.vetoReasons);
    }
    for (const ScriptAbility &r : face.replacements) {
        result.vetoReasons.append(QStringLiteral("replacement:") + (r.isValid() ? r.api : QStringLiteral("?")));
    }
    result.vetoed = !result.vetoReasons.isEmpty();

    for (int i = 0; i < face.abilities.size(); ++i) {
        const ScriptAbility &a = face.abilities[i];
        AbilitySupport entry;
        entry.source = QStringLiteral("A:%1").arg(i);
        entry.api = a.api;
        checkChain(face, a, entry.reasons);
        entry.supported = entry.reasons.isEmpty() && !result.vetoed;
        result.abilities.append(entry);
    }
    // Triggers are offered, never auto-run, and offering is not built yet (build order step 7).
    for (int i = 0; i < face.triggers.size(); ++i) {
        AbilitySupport entry;
        entry.source = QStringLiteral("T:%1").arg(i);
        entry.api = face.triggers[i].api;
        entry.reasons.append(QStringLiteral("trigger:") + entry.api);
        result.abilities.append(entry);
    }
    return result;
}

bool FaceSupport::anythingAutomated(const CardFace &face) const
{
    if (vetoed) {
        return false;
    }
    if (!face.statics.isEmpty()) {
        return true;
    }
    for (const AbilitySupport &a : abilities) {
        if (a.supported) {
            return true;
        }
    }
    return false;
}

} // namespace rules
