#include "static_checks.h"

#include "../cant_target.h"
#include "../life_static.h"

namespace rules
{
namespace statics
{

/// Mode$ CantTarget (CANT-TARGET), and the life locks (CantChangeLife / CantGainLife / CantLoseLife).
bool checkCantTarget(const CardFace &, const ScriptAbility &ability, QStringList &reasons)
{
    if (const LifeStatic life = LifeStatic::parse(ability); life.present) {
        for (const QString &reason : life.reasons) {
            reasons.append(QStringLiteral("static:") + ability.api + QLatin1Char(':') + reason);
        }
        return true;
    }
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
