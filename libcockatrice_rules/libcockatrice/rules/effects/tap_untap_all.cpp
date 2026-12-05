// TapAll and UntapAll: the support side. The resolve side is game/effects/tap_untap_all_handler.cpp in the
// network library.

#include "../effect_registry.h"

namespace rules
{

namespace
{

/// Taps or untaps every permanent matching ValidCards$. Nothing is targeted, and the selector is the only
/// parameter, so anything else the script says (RememberTapped$, Defined$...) keeps the link manual.
QStringList checkTapUntapAll(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidCards"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (!ability.has(QStringLiteral("ValidCards"))) {
        reasons.append(QStringLiteral("valid:%1.nothing-valid").arg(ability.api));
    }
    if (ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:%1").arg(ability.api));
    }
    return reasons;
}

} // namespace

void registerTapUntapAllChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkTapUntapAll;
    registry.add(QStringLiteral("TapAll"), check);
    registry.add(QStringLiteral("UntapAll"), check);
}

} // namespace rules
