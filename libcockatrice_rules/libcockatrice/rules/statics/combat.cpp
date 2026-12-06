#include "static_checks.h"

#include "../combat_restriction.h"

namespace rules
{
namespace statics
{

/// CombatRestriction (CR-S2, COMBAT-RESTRICT-2).
bool checkCombatRestriction(const CardFace &face, const ScriptAbility &ability, QStringList &reasons)
{
    // A combat restriction the server reports as advisory issues (CR-S2): supported ones don't veto the card.
    // Conditional and unknown Target$ ones are unsupported and fall through to the veto below.
    if (const CombatRestriction combat = CombatRestriction::parse(ability); combat.isSupported() &&
                                                                      combat.condition.unmeasurable(face.svars).isEmpty()) {
        // COMBAT-RESTRICT-2: the combat part is applied; the other modes of a combined Mode$ stay manual.
        for (const QString &mode : combat.manualModes) {
            reasons.append(QStringLiteral("static:mode.") + mode);
        }
        return true;
    }
    return false;
}

} // namespace statics
} // namespace rules
