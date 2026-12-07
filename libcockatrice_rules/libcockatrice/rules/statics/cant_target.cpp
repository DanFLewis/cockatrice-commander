#include "static_checks.h"

#include "../cant_target.h"

namespace rules
{
namespace statics
{

/// Mode$ CantTarget (CANT-TARGET).
bool checkCantTarget(const CardFace &, const ScriptAbility &ability, QStringList &reasons)
{
    const CantTargetStatic spec = CantTargetStatic::parse(ability);
    if (!spec.present) {
        return false;
    }
    for (const QString &reason : spec.reasons) {
        reasons.append(QStringLiteral("static:CantTarget:") + reason);
    }
    return true;
}

} // namespace statics
} // namespace rules
