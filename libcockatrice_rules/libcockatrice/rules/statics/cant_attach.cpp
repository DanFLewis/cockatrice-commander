#include "static_checks.h"

#include "../cant_attach.h"

namespace rules
{
namespace statics
{

/// Mode$ CantAttach (CANTATTACH).
bool checkCantAttach(const CardFace &, const ScriptAbility &ability, QStringList &reasons)
{
    const CantAttachStatic spec = CantAttachStatic::parse(ability);
    if (!spec.present) {
        return false;
    }
    for (const QString &reason : spec.reasons) {
        reasons.append(QStringLiteral("static:CantAttach:") + reason);
    }
    return true;
}

} // namespace statics
} // namespace rules
