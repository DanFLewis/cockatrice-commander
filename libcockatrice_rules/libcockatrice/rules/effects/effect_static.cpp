// Effect with static abilities until end of turn: the support side. The resolve side is
// game/effects/effect_static_handler.cpp in the network library. The static is read by the same three computes
// that read a permanent's `S:` lines (P/T, granted keywords, combat restrictions), so only a static one of them
// can evaluate is supported; everything else (Triggers$, ReplacementEffects$, other durations, remembered cards,
// statics that act outside combat and P/T) stays manual with a reason.

#include "effect_static.h"

#include "../combat_restriction.h"
#include "../effect_registry.h"
#include "../keyword_grant.h"
#include "../pt_static.h"
#include "../target_spec.h"

#include <utility>

namespace rules
{

namespace
{

bool endOfTurnDuration(const QString &value)
{
    const QString duration = value.trimmed();
    return duration.isEmpty() || duration == QLatin1String("EOT") || duration == QLatin1String("EndOfTurn") ||
           duration == QLatin1String("UntilEndOfTurn");
}

} // namespace

ScriptAbility effectTriggerLine(const QString &svarValue)
{
    ScriptAbility line = ScriptAbility::parse(svarValue);
    for (int i = line.params.size() - 1; i >= 0; --i) {
        if (line.params[i].first == QLatin1String("TriggerZones") && line.params[i].second.trimmed() == QLatin1String("Command")) {
            line.params.removeAt(i);
        }
    }
    return line;
}

EffectStaticSpec EffectStaticSpec::parse(const ScriptAbility &link, const QMap<QString, QString> &svars)
{
    EffectStaticSpec spec;
    static const QSet<QString> allowed = {"StaticAbilities", "Triggers", "Duration", "Name", "Defined", "Image",
                                         "RememberObjects", "ExileOnMoved", "ForgetOnMoved", "ValidTgts", "TargetMin", "TargetMax"};
    spec.reasons = checkLinkParams(link, allowed, false);
    if (link.has(QStringLiteral("Defined")) && link.param(QStringLiteral("Defined")).trimmed() != QLatin1String("You")) {
        spec.reasons.append(QStringLiteral("param:Effect.Defined"));
    }

    // FX-S4: the cards the effect remembers, and what happens when one of them moves.
    spec.rememberObjects = link.param(QStringLiteral("RememberObjects")).trimmed();
    spec.exileOnMoved = link.param(QStringLiteral("ExileOnMoved")).trimmed();
    spec.forgetOnMoved = link.param(QStringLiteral("ForgetOnMoved")).trimmed();
    static const QSet<QString> rememberForms = {"Targeted", "Self", "Remembered", "RememberedCard"};
    static const QSet<QString> moveZones = {"Battlefield", "Exile", "Graveyard"};
    if (link.has(QStringLiteral("RememberObjects")) && !rememberForms.contains(spec.rememberObjects)) {
        spec.reasons.append(QStringLiteral("param:Effect.RememberObjects.") + spec.rememberObjects);
    }
    if (spec.rememberObjects == QLatin1String("Targeted")) {
        if (!link.has(QStringLiteral("ValidTgts"))) {
            spec.reasons.append(QStringLiteral("targets:none")); // the parent's target is not kept
        } else if (TargetSpec::parse(link.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
            spec.reasons.append(QStringLiteral("valid:Player"));
        }
    } else if (link.has(QStringLiteral("ValidTgts"))) {
        spec.reasons.append(QStringLiteral("param:Effect.ValidTgts")); // a target nothing reads
    }
    for (const auto &[key, zone] : {std::pair<QString, QString>{QStringLiteral("ExileOnMoved"), spec.exileOnMoved},
                                    std::pair<QString, QString>{QStringLiteral("ForgetOnMoved"), spec.forgetOnMoved}}) {
        if (!link.has(key)) {
            continue;
        }
        if (!link.has(QStringLiteral("RememberObjects"))) {
            spec.reasons.append(QStringLiteral("param:Effect.%1.nothing-remembered").arg(key)); // no object to watch
        } else if (!moveZones.contains(zone)) {
            spec.reasons.append(QStringLiteral("param:Effect.%1.%2").arg(key, zone)); // Stack, Hand, Library, ...
        }
    }
    if (link.has(QStringLiteral("ExileOnMoved")) && link.has(QStringLiteral("ForgetOnMoved"))) {
        spec.reasons.append(QStringLiteral("param:Effect.ForgetOnMoved.with-ExileOnMoved"));
    }

    // Triggers$: each named SVar is a trigger line. A mode the server can't offer, or an Execute chain it can't run,
    // keeps the whole Effect manual (the reason is the trigger's own).
    static thread_local int depth = 0; // a trigger whose chain holds another Effect is read, not recursed forever
    if (link.has(QStringLiteral("Triggers"))) {
        const QStringList names = link.param(QStringLiteral("Triggers")).split(QLatin1Char(','), Qt::SkipEmptyParts);
        if (names.isEmpty() || names.size() >= kEffectTriggerStride || depth > 2) {
            spec.reasons.append(QStringLiteral("trigger:count"));
        } else {
            CardFace scratch; // checkChain reads only the SVars of the face the trigger came from
            scratch.svars = svars;
            ++depth;
            for (const QString &raw : names) {
                const QString triggerName = raw.trimmed();
                if (triggerName.isEmpty() || triggerName.contains(QLatin1Char(' ')) || spec.triggers.contains(triggerName)) {
                    spec.reasons.append(QStringLiteral("trigger:count"));
                    continue;
                }
                if (!svars.contains(triggerName)) {
                    spec.reasons.append(QStringLiteral("svar-missing:") + triggerName);
                    continue;
                }
                const ScriptAbility trigger = effectTriggerLine(svars.value(triggerName));
                if (link.has(QStringLiteral("RememberObjects")) || svars.value(triggerName).contains(QLatin1String("Remembered"))) {
                    spec.reasons.append(QStringLiteral("trigger:remembered")); // triggers don't read the remembered set yet
                }
                if (!trigger.isValid() || trigger.kind != QLatin1String("Mode")) {
                    spec.reasons.append(QStringLiteral("trigger:unparsed"));
                    continue;
                }
                spec.reasons.append(checkTriggerLine(scratch, trigger));
                spec.triggers.append(triggerName);
            }
            --depth;
        }
    }

    const QString duration = link.param(QStringLiteral("Duration")).trimmed();
    if (duration == QLatin1String("Permanent") && !spec.triggers.isEmpty()) {
        spec.permanent = true; // an emblem: the triggers stay for the rest of the game
    } else if (!endOfTurnDuration(duration)) {
        spec.reasons.append(QStringLiteral("duration:") + duration);
    }

    const QString name = link.param(QStringLiteral("StaticAbilities")).trimmed();
    if (name.isEmpty() && !spec.triggers.isEmpty()) {
        spec.reasons.removeDuplicates();
        return spec;
    }
    if (name.isEmpty() || name.contains(QLatin1Char(',')) || name.contains(QLatin1Char(' '))) {
        spec.reasons.append(QStringLiteral("static:count"));
        return spec;
    }
    if (!svars.contains(name)) {
        spec.reasons.append(QStringLiteral("svar-missing:") + name);
        return spec;
    }
    spec.svar = name;
    if (svars.value(name).contains(QLatin1String("IsRemembered")) && spec.rememberObjects.isEmpty()) {
        spec.reasons.append(QStringLiteral("static:remembered")); // reads a remembering this link never made
    }
    spec.ability = ScriptAbility::parse(svars.value(name));
    if (!spec.ability.isValid() || spec.ability.kind != QLatin1String("Mode")) {
        spec.reasons.append(QStringLiteral("static:unparsed"));
        return spec;
    }
    bool usable = false;
    const PtStatic pt = PtStatic::parse(spec.ability, svars);
    if (pt.kind == PtStatic::Additive && !pt.defining && pt.reasons.isEmpty()) {
        usable = true;
    } else if (pt.kind != PtStatic::None) {
        spec.reasons.append(QStringLiteral("static:pt"));
    }
    const KeywordGrant grant = KeywordGrant::parse(spec.ability, svars);
    if (grant.present) {
        if (grant.supported()) {
            usable = true;
        } else {
            spec.reasons.append(QStringLiteral("static:keyword"));
        }
    }
    const CombatRestriction restriction = CombatRestriction::parse(spec.ability);
    if (restriction.kind != CombatRestriction::None) {
        if (restriction.isSupported() && restriction.kind != CombatRestriction::IgnoreDefender) {
            usable = true;
        } else {
            spec.reasons.append(QStringLiteral("static:combat"));
        }
    }
    if (!usable && spec.reasons.isEmpty()) {
        spec.reasons.append(QStringLiteral("static:mode.") + spec.ability.api);
    }
    spec.reasons.removeDuplicates();
    return spec;
}

namespace
{

QStringList checkEffect(const ScriptAbility &ability, bool, const QMap<QString, QString> *svars)
{
    if (!svars) {
        return {QStringLiteral("static:svars")};
    }
    return EffectStaticSpec::parse(ability, *svars).reasons;
}

} // namespace

void registerEffectStaticChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = [](const ScriptAbility &, bool) { return QStringList{QStringLiteral("static:svars")}; };
    check.checkWithSvars = checkEffect;
    registry.add(QStringLiteral("Effect"), check);
}

} // namespace rules
