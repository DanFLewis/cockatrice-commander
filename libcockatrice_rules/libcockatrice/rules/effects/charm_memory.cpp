// CharmMemory: the support side of the internal link the Charm resolver splices in after a mode choice, so a card
// with ChoiceRestriction$ remembers what it picked. The resolve side is game/effects/charm_memory_handler.cpp.

#include "../effect_registry.h"

namespace rules
{

namespace
{

QStringList checkCharmMemory(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Ability", "Restriction", "Modes"};
    return checkLinkParams(ability, allowed, playerChosen);
}

} // namespace

void registerCharmMemoryChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkCharmMemory;
    check.changesBoard = false;
    registry.add(QStringLiteral("CharmMemory"), check);
}

} // namespace rules
