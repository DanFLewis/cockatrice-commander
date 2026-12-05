// Animate: the support side. The resolve side is game/effects/animate_handler.cpp in the network library.

#include "../animate_spec.h"
#include "../effect_registry.h"

namespace rules
{

namespace
{

/// `Animate` on the ability's own permanent or on one targeted permanent, or `AnimateAll` on every matching
/// permanent, until end of turn or permanently, giving a power and toughness, added types and keywords.
/// UntilHostLeavesPlay, colours, removed types, abilities and
/// triggers (everything AnimateSpec lists in `unsupported`) stay manual.
QStringList checkAnimate(const ScriptAbility &ability, bool, const QMap<QString, QString> *svars)
{
    const QMap<QString, QString> none;
    const AnimateSpec spec = AnimateSpec::parse(ability, svars ? *svars : none);
    QStringList reasons = spec.unsupported;
    if (spec.defineTargeted) {
        reasons.append(QStringLiteral("defined:Targeted"));
    }
    if (spec.duration == AnimateSpec::UntilHostLeavesPlay) {
        reasons.append(QStringLiteral("duration:host-leaves-play"));
    }
    if (!spec.colors.isEmpty() || spec.overwriteColors) {
        reasons.append(QStringLiteral("animate:colors"));
    }
    if (spec.removeCardTypes || spec.removeSubTypes) {
        reasons.append(QStringLiteral("animate:remove-types"));
    }
    if ((spec.powerIsExpr && spec.powerExpr.usesTarget()) || (spec.toughnessIsExpr && spec.toughnessExpr.usesTarget())) {
        reasons.append(QStringLiteral("animate:target-count"));
    }
    if (spec.hasPower != spec.hasToughness) {
        reasons.append(QStringLiteral("animate:half-pt"));
    }
    reasons.removeDuplicates();
    return reasons;
}

} // namespace

void registerAnimateChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = [](const ScriptAbility &ability, bool playerChosen) {
        return checkAnimate(ability, playerChosen, nullptr);
    };
    check.checkWithSvars = checkAnimate;
    check.changesBoard = true;
    registry.add(QStringLiteral("Animate"), check);
    registry.add(QStringLiteral("AnimateAll"), check);
}

} // namespace rules
