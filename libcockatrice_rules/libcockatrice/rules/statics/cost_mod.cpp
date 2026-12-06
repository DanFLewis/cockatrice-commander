#include "static_checks.h"

#include "../cost_modifier.h"

namespace rules
{
namespace statics
{

/// ReduceCost / RaiseCost (COST-S1).
bool checkCostModifier(const CardFace &face, const ScriptAbility &ability, QStringList &reasons)
{
    // COST-S1: ReduceCost / RaiseCost are priced by the server when it plans a payment (CostPayer); one it can
    // read is supported, one it can't stays manual with the part that is unreadable.
    if (CostModifier::isCostModifier(ability)) {
        const CostModifier mod = CostModifier::parse(ability, face.svars);
        QStringList why = mod.reasons;
        if (mod.activator == CostModifier::Activator::Other) {
            why.append(QStringLiteral("activator:") + mod.activatorText);
        }
        if (mod.applies == CostModifier::Applies::Spell && !mod.validSpell.isEmpty()) {
            why.append(QStringLiteral("validSpell:") + mod.validSpell);
        }
        why.removeDuplicates();
        if (why.isEmpty()) {
            return true;
        }
        for (const QString &reason : why) {
            reasons.append(QStringLiteral("static:") + ability.api + QLatin1Char(':') + reason);
        }
        return true;
    }
    return false;
}

} // namespace statics
} // namespace rules
