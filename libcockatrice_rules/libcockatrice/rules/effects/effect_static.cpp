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

EffectStaticSpec EffectStaticSpec::parse(const ScriptAbility &link, const QMap<QString, QString> &svars)
{
    EffectStaticSpec spec;
    static const QSet<QString> allowed = {"StaticAbilities", "Duration", "Name", "Defined"};
    spec.reasons = checkLinkParams(link, allowed, false);
    if (link.has(QStringLiteral("Defined")) && link.param(QStringLiteral("Defined")).trimmed() != QLatin1String("You")) {
        spec.reasons.append(QStringLiteral("param:Effect.Defined"));
    }
    if (!endOfTurnDuration(link.param(QStringLiteral("Duration")))) {
        spec.reasons.append(QStringLiteral("duration:") + link.param(QStringLiteral("Duration")).trimmed());
    }
    const QString name = link.param(QStringLiteral("StaticAbilities")).trimmed();
    if (name.isEmpty() || name.contains(QLatin1Char(',')) || name.contains(QLatin1Char(' '))) {
        spec.reasons.append(QStringLiteral("static:count"));
        return spec;
    }
    if (!svars.contains(name)) {
        spec.reasons.append(QStringLiteral("svar-missing:") + name);
        return spec;
    }
    spec.svar = name;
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
