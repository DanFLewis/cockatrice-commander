#include "ability_grant.h"

#include "effect_registry.h"
#include "keyword_grant.h"
#include "mana_ability.h"
#include "cost.h"
#include "script_support.h"

#include <QSet>

namespace rules
{

namespace
{

QStringList namesOf(const ScriptAbility &ability, const QString &key)
{
    QStringList names;
    for (const QString &raw : ability.param(key).split(QLatin1Char('&'))) {
        const QString name = raw.trimmed();
        if (!name.isEmpty()) {
            names.append(name);
        }
    }
    return names;
}

bool grantsMore(const ScriptAbility &line)
{
    return line.has(QStringLiteral("AddAbility")) || line.has(QStringLiteral("AddTrigger")) ||
           line.has(QStringLiteral("AddStaticAbility"));
}

} // namespace

AbilityGrant AbilityGrant::parse(const ScriptAbility &ability, const CardFace &grantorFace)
{
    AbilityGrant result;
    if (!ability.isValid() || ability.kind != QLatin1String("Mode") || ability.api != QLatin1String("Continuous") ||
        !(grantsMore(ability) || ability.has(QStringLiteral("AddSVar")))) {
        return result;
    }
    if (ability.has(QStringLiteral("AffectedZone")) &&
        ability.param(QStringLiteral("AffectedZone")).trimmed() != QLatin1String("Battlefield")) {
        return result;
    }
    result.present = true;

    static const QSet<QString> allowed = {"Affected",   "AffectedDefined", "AddAbility",     "AddTrigger",
                                          "AddStaticAbility", "AddSVar",   "AddKeyword",     "AddPower",
                                          "AddToughness", "AddType",       "AffectedZone",   "EffectZone",
                                          "CheckSVar",  "SVarCompare",     "IsPresent",      "PresentCompare",
                                          "PresentZone", "Condition"}; // the Add* of other grants are judged by theirs
    for (const auto &param : ability.params) {
        if (!isIgnoredParam(param.first) && !allowed.contains(param.first)) {
            result.unsupported.append(QStringLiteral("param:") + param.first);
        }
    }
    result.condition = StaticCondition::parse(ability);
    if (result.condition.conditional) {
        result.unsupported.append(result.condition.reasons);
        if (result.condition.isSupported()) {
            result.unsupported.append(result.condition.unmeasurable(grantorFace.svars));
        }
    }
    if (ability.has(QStringLiteral("EffectZone")) &&
        ability.param(QStringLiteral("EffectZone")).trimmed() != QLatin1String("Battlefield")) {
        result.unsupported.append(QStringLiteral("param:EffectZone"));
    }
    const QString selector = continuousAffectedSelector(ability, result.unsupported);
    if (!selector.isEmpty()) {
        result.affected = ValidSelector::parse(selector);
        for (const QString &part : result.affected.unsupported) {
            result.unsupported.append(QStringLiteral("valid:") + part);
        }
    }

    // AddAbility$: each name is an SVar holding an `AB$` / `SP$`-style line; checked with its whole SubAbility$ chain.
    result.abilities = namesOf(ability, QStringLiteral("AddAbility"));
    for (const QString &name : result.abilities) {
        const ScriptAbility line = ScriptAbility::parse(grantorFace.svars.value(name));
        bool bad = !line.isValid();
        if (!bad) {
            bad = !checkAbilityChain(grantorFace, line).isEmpty();
        }
        if (bad) {
            result.unsupported.append(QStringLiteral("static-param:Continuous.AddAbility") +
                                      (line.isValid() ? QStringLiteral(".") + line.api : QString()));
        }
    }
    // AddTrigger$: each name is an SVar holding a `Mode$ ...` trigger line whose Execute$ is on the grantor's face.
    result.triggers = namesOf(ability, QStringLiteral("AddTrigger"));
    for (const QString &name : result.triggers) {
        const ScriptAbility line = ScriptAbility::parse(grantorFace.svars.value(name));
        if (!line.isValid() || !checkTriggerLine(grantorFace, line).isEmpty()) {
            result.unsupported.append(QStringLiteral("static-param:Continuous.AddTrigger"));
        }
    }
    // AddStaticAbility$: one pass only, a granted static may not itself grant abilities.
    result.statics = namesOf(ability, QStringLiteral("AddStaticAbility"));
    for (const QString &name : result.statics) {
        const ScriptAbility line = ScriptAbility::parse(grantorFace.svars.value(name));
        if (!line.isValid()) {
            result.unsupported.append(QStringLiteral("static-param:Continuous.AddStaticAbility"));
        } else if (grantsMore(line)) {
            result.unsupported.append(QStringLiteral("grant:nested"));
        } else if (!checkStaticLine(grantorFace, line).isEmpty()) {
            result.unsupported.append(QStringLiteral("static-param:Continuous.AddStaticAbility"));
        }
    }
    result.addSvars = namesOf(ability, QStringLiteral("AddSVar"));
    for (const QString &name : result.addSvars) {
        if (!grantorFace.svars.contains(name)) {
            result.unsupported.append(QStringLiteral("svar-missing:") + name);
        }
    }
    result.unsupported.removeDuplicates();
    result.manaOnly = result.present && !result.abilities.isEmpty() && result.triggers.isEmpty() &&
                      result.statics.isEmpty() && result.addSvars.isEmpty();
    result.triggerOnly = result.present && !result.triggers.isEmpty() && result.abilities.isEmpty() &&
                         result.statics.isEmpty();
    for (const QString &name : result.abilities) {
        if (!result.manaOnly) {
            break;
        }
        result.manaOnly = parseGrantedMana(grantorFace, ScriptAbility::parse(grantorFace.svars.value(name)), name)
                              .unsupported.isEmpty();
    }
    result.activatedOnly = result.present && !result.abilities.isEmpty() && result.triggers.isEmpty() &&
                           result.statics.isEmpty() && result.addSvars.isEmpty() && !result.manaOnly;
    for (const QString &name : result.abilities) {
        if (!result.activatedOnly) {
            break;
        }
        const ScriptAbility line = ScriptAbility::parse(grantorFace.svars.value(name));
        result.activatedOnly = line.isValid() && line.kind == QLatin1String("AB") &&
                               line.api != QLatin1String("Mana") && line.api != QLatin1String("ManaReflected") &&
                               !line.has(QStringLiteral("ActivationZone")) &&
                               !line.has(QStringLiteral("Planeswalker")) &&
                               ActivationRestriction::parse(line).limit == 0 &&
                               Cost::parse(line.param(QStringLiteral("Cost"))).isSupported();
    }
    return result;
}

} // namespace rules
