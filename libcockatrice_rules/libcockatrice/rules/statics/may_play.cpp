#include "static_checks.h"

#include "../play_permission_static.h"

namespace rules
{
namespace statics
{

/// MayPlay$ on a Continuous static (PLAY-PERMISSION): the server feeds it into the play-permission state.
bool checkMayPlay(const CardFace &, const ScriptAbility &ability, QStringList &reasons)
{
    const PlayPermissionStatic permission = PlayPermissionStatic::parse(ability);
    if (!permission.present) {
        return false;
    }
    for (const QString &reason : permission.reasons) {
        reasons.append(QStringLiteral("static:MayPlay:") + reason);
    }
    return true;
}

} // namespace statics
} // namespace rules
