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
    if (permission.limit > 0) {
        // Only an Effect's stored grants can be spent together; a card's own static is derived on every call.
        reasons.append(QStringLiteral("static:MayPlay:mayplay:limit"));
    }
    return true;
}

/// MayLookAt$ on a Continuous static (MAYLOOKAT-TOPLIB): the server derives the library's top-card properties from
/// it. Lines that also say MayPlay$ are taken by checkMayPlay, which reads this part through LookTopStatic.
bool checkMayLookAt(const CardFace &, const ScriptAbility &ability, QStringList &reasons)
{
    const LookTopStatic look = LookTopStatic::parse(ability);
    if (!look.present) {
        return false;
    }
    for (const QString &reason : look.reasons) {
        reasons.append(QStringLiteral("static:MayLookAt:") + reason);
    }
    return true;
}

} // namespace statics
} // namespace rules
