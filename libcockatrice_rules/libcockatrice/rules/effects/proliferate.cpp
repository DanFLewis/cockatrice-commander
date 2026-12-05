// Proliferate: the support side. The resolve side is game/effects/proliferate_handler.cpp in the network library.

#include "../effect_registry.h"

namespace rules
{

namespace
{

/// Proliferate takes no parameters of its own: the caster picks the permanents and players. Amount$ (repeat),
/// conditions and anything else keep the link manual.
QStringList checkProliferate(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed;
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:%1").arg(ability.api));
    }
    return reasons;
}

} // namespace

void registerProliferateChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkProliferate;
    check.changesBoard = true;
    registry.add(QStringLiteral("Proliferate"), check);
}

} // namespace rules
