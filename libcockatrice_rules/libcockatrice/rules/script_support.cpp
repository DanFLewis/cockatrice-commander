#include "script_support.h"

#include "target_spec.h"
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
        {"ChangeZone", {"ValidTgts", "Origin", "Destination", "LibraryPosition", "TargetMin", "TargetMax"}},
        // Damage prevention is not modelled, so "can't be prevented" changes nothing.
        {"DealDamage", {"ValidTgts", "NumDmg", "NoPrevention", "TargetMin", "TargetMax"}},
        // Clears Forge's remembered/imprinted bookkeeping, which the server does not keep.
        {"Cleanup", {}},
        // Prompts (docs/forge-rules.md, step 4): the caster picks modes or a player.
        {"Charm", {"Choices", "CharmNum", "MinCharmNum"}},
        {"ChoosePlayer", {"Defined", "Choices", "ChoiceTitle"}},
    };
    return apis;
}

/// Parameters any ability may carry: chaining and costs. Costs are not paid or checked yet.
const QSet<QString> &commonParams()
{
    static const QSet<QString> params = {"Cost", "SubAbility", "Optional", "OptionalDecider"};
    return params;
}

/// Parameters whose value must be a plain integer until expressions (X, Count$...) exist.
const QSet<QString> &numericParams()
{
    static const QSet<QString> params = {"NumCards",   "LifeAmount", "NumDmg", "AddPower",
                                         "AddToughness", "CharmNum",  "MinCharmNum"};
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

void checkParams(const ScriptAbility &ability, const QSet<QString> &allowed, QStringList &reasons, bool playerChosen)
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
        if (key == QLatin1String("Optional") && value.trimmed() != QLatin1String("True")) {
            reasons.append(QStringLiteral("param:%1.Optional").arg(ability.api));
            continue;
        }
        if (key == QLatin1String("OptionalDecider") && value.trimmed() != QLatin1String("You")) {
            reasons.append(QStringLiteral("param:%1.OptionalDecider").arg(ability.api));
            continue;
        }
        if (key == QLatin1String("Choices") && ability.api == QLatin1String("ChoosePlayer")) {
            if (value.trimmed() != QLatin1String("Player") && value.trimmed() != QLatin1String("Player.Opponent")) {
                reasons.append(QStringLiteral("valid:ChoosePlayer.") + value.trimmed());
            }
            continue;
        }
        if (key == QLatin1String("Defined") && ability.api == QLatin1String("ChoosePlayer")) {
            if (value.trimmed() != QLatin1String("You")) {
                reasons.append(QStringLiteral("defined:ChoosePlayer.") + value.trimmed());
            }
            continue;
        }
        if (key == QLatin1String("Defined") && allowed.contains(key) && value.trimmed() == QLatin1String("ChosenPlayer")) {
            if (!playerChosen) {
                reasons.append(QStringLiteral("defined:%1.ChosenPlayer").arg(ability.api));
            }
            continue;
        }
        if (key == QLatin1String("Choices") && ability.api == QLatin1String("Charm")) {
            continue; // the mode SVars are checked as chains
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
        if (key == QLatin1String("ValidTgts") && allowed.contains(key)) {
            for (const QString &part : TargetSpec::parse(value).unsupported) {
                reasons.append(QStringLiteral("valid:") + part);
            }
            continue;
        }
        if (key == QLatin1String("LibraryPosition") && allowed.contains(key) && value.trimmed() != QLatin1String("0") &&
            value.trimmed() != QLatin1String("-1")) {
            reasons.append(QStringLiteral("expr:%1.%2").arg(ability.api, key));
            continue;
        }
        if (!allowed.contains(key) && !commonParams().contains(key)) {
            reasons.append(QStringLiteral("param:%1.%2").arg(ability.api, key));
        } else if (numericParams().contains(key) && !isInteger(value)) {
            reasons.append(QStringLiteral("expr:%1.%2").arg(ability.api, key));
        }
    }
}

/// What a single-target effect can target and where it moves things. Targets come from arrows,
/// which give one target per spell (docs/forge-rules.md, build order step 5).
void checkTargets(const ScriptAbility &ability, QStringList &reasons)
{
    const QString &api = ability.api;
    const bool moves = api == QLatin1String("Destroy") || api == QLatin1String("ChangeZone");
    const bool damages = api == QLatin1String("DealDamage");
    if (!ability.has(QStringLiteral("ValidTgts"))) {
        if (moves || damages) {
            reasons.append(QStringLiteral("targets:none"));
        }
    } else {
        const TargetSpec spec = TargetSpec::parse(ability.param(QStringLiteral("ValidTgts")));
        if (moves && spec.players != TargetSpec::None) {
            reasons.append(QStringLiteral("valid:Player"));
        }
        if (damages && spec.players == TargetSpec::None) {
            reasons.append(QStringLiteral("damage:cards-only"));
        }
        if (damages && !ability.has(QStringLiteral("NumDmg"))) {
            reasons.append(QStringLiteral("expr:DealDamage.NumDmg"));
        }
        if (api == QLatin1String("GainLife") || api == QLatin1String("LoseLife")) {
            for (const QString &term : spec.cardTerms) {
                reasons.append(QStringLiteral("valid:") + term);
            }
        }
    }
    if (api == QLatin1String("ChangeZone")) {
        static const QSet<QString> destinations = {"Graveyard", "Exile", "Hand", "Library"};
        const QString origin = ability.param(QStringLiteral("Origin"), QStringLiteral("(none)")).trimmed();
        const QString destination = ability.param(QStringLiteral("Destination"), QStringLiteral("(none)")).trimmed();
        if (origin != QLatin1String("Battlefield")) {
            reasons.append(QStringLiteral("zone:ChangeZone.Origin.") + origin);
        }
        if (!destinations.contains(destination)) {
            reasons.append(QStringLiteral("zone:ChangeZone.Destination.") + destination);
        }
    }
}

/// Checks one ability and everything it chains into through SubAbility$. @p targeted counts the
/// links with targets; arrows can only supply one.
void checkChain(const CardFace &face,
                const ScriptAbility &ability,
                QStringList &reasons,
                int &targeted,
                bool &playerChosen,
                int depth = 0)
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
        checkParams(ability, api.value(), reasons, playerChosen);
        checkTargets(ability, reasons);
    }
    if (ability.api == QLatin1String("ChoosePlayer")) {
        playerChosen = true;
    }
    if (ability.api == QLatin1String("Charm")) {
        // Each mode is checked on its own; which one runs is only known after the caster picks,
        // and the one-arrow rule is enforced then.
        const QStringList modes = ability.param(QStringLiteral("Choices")).split(',', Qt::SkipEmptyParts);
        if (modes.isEmpty()) {
            reasons.append(QStringLiteral("param:Charm.Choices"));
        }
        for (const QString &mode : modes) {
            const QString name = mode.trimmed();
            if (!face.svars.contains(name)) {
                reasons.append(QStringLiteral("svar-missing:") + name);
                continue;
            }
            int modeTargeted = 0;
            bool modeChosen = playerChosen;
            checkChain(face, ScriptAbility::parse(face.svars.value(name)), reasons, modeTargeted, modeChosen,
                       depth + 1);
        }
    }
    if (ability.has(QStringLiteral("ValidTgts")) && ++targeted == 2) {
        reasons.append(QStringLiteral("targets:many"));
    }

    const QString sub = ability.param(QStringLiteral("SubAbility"));
    if (sub.isEmpty()) {
        return;
    }
    if (!face.svars.contains(sub)) {
        reasons.append(QStringLiteral("svar-missing:") + sub);
        return;
    }
    checkChain(face, ScriptAbility::parse(face.svars.value(sub)), reasons, targeted, playerChosen, depth + 1);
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
        int targeted = 0;
        bool playerChosen = false;
        checkChain(face, a, entry.reasons, targeted, playerChosen);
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
