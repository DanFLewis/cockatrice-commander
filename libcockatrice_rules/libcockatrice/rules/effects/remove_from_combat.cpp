// RemoveFromCombat: the support side. The resolve side is game/effects/remove_from_combat_handler.cpp in the network
// library.
//
// The creatures are the ability's own permanent (no Defined$ or `Self`), the link's target (`ValidTgts$`, usually
// `Creature.attacking,Creature.blocking`) or a card-valued `Defined$` (Targeted, Enchanted, TriggeredAttackerLKICopy,
// `Valid ...`). `UnblockCreaturesBlockedOnlyBy$` (attackers that only the removed creature blocked become unblocked)
// reads Self, Targeted or a card-valued form of the same creatures. RememberRemovedFromCombat$ stays manual.

#include "../defined_spec.h"
#include "../effect_registry.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

QStringList checkRemoveFromCombat(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidTgts", "TargetMin", "TargetMax", "UnblockCreaturesBlockedOnlyBy"};
    ScriptAbility rest = ability;
    rest.params.removeIf([](const QPair<QString, QString> &pair) {
        return pair.first == QLatin1String("Defined") || pair.first == QLatin1String("UnblockCreaturesBlockedOnlyBy");
    });
    QStringList reasons = checkLinkParams(rest, allowed, playerChosen);
    const QString api = QStringLiteral("RemoveFromCombat");
    if (ability.has(QStringLiteral("ValidTgts"))) {
        if (TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
            reasons.append(QStringLiteral("valid:Player"));
        }
        const QString defined = ability.param(QStringLiteral("Defined")).trimmed();
        if (ability.has(QStringLiteral("Defined")) && defined != QLatin1String("Targeted")) {
            reasons.append(QStringLiteral("targets:RemoveFromCombat.defined"));
        }
    } else if (ability.has(QStringLiteral("Defined"))) {
        reasons.append(DefinedSpec::parse(ability.param(QStringLiteral("Defined")).trimmed()).reasons(api, true));
    }
    if (ability.has(QStringLiteral("UnblockCreaturesBlockedOnlyBy"))) {
        const QString who = ability.param(QStringLiteral("UnblockCreaturesBlockedOnlyBy")).trimmed();
        const QString defined = ability.param(QStringLiteral("Defined")).trimmed();
        // Only the removed creatures themselves: Self when the ability's own permanent is removed, Targeted for a
        // target.
        const bool own = who == QLatin1String("Self") && (defined.isEmpty() || defined == QLatin1String("Self"));
        const bool targeted = who == QLatin1String("Targeted") && ability.has(QStringLiteral("ValidTgts"));
        if (!own && !targeted) {
            reasons.append(QStringLiteral("param:RemoveFromCombat.UnblockCreaturesBlockedOnlyBy"));
        }
    }
    reasons.removeDuplicates();
    return reasons;
}

} // namespace

void registerRemoveFromCombatChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkRemoveFromCombat;
    check.changesBoard = true;
    registry.add(QStringLiteral("RemoveFromCombat"), check);
}

} // namespace rules
