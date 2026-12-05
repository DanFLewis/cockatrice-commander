// Tap and Untap: the support side. The resolve side is game/effects/tap_untap_handler.cpp in the network library.

#include "../effect_registry.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

/// Taps or untaps the one targeted permanent; players can't be targeted and nothing untargeted is supported.
QStringList checkTapUntap(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidTgts", "TargetMin", "TargetMax"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (!ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:none"));
    } else if (TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
        reasons.append(QStringLiteral("valid:Player"));
    }
    return reasons;
}

} // namespace

void registerTapUntapChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkTapUntap;
    registry.add(QStringLiteral("Tap"), check);
    registry.add(QStringLiteral("Untap"), check);
}

} // namespace rules
