#include "untap_other_static.h"

#include "script_support.h"

#include <QSet>

namespace rules
{

UntapOtherStatic UntapOtherStatic::parse(const ScriptAbility &ability)
{
    UntapOtherStatic result;
    if (!ability.isValid() || ability.kind != QLatin1String("Mode") || ability.api != QLatin1String("UntapOtherPlayer")) {
        return result;
    }
    result.present = true;

    static const QSet<QString> allowed = {"ValidCard", "ValidPlayer", "EffectZone"};
    for (const auto &[key, value] : ability.params) {
        if (isIgnoredParam(key) || key == QLatin1String("Secondary") || allowed.contains(key)) {
            continue;
        }
        result.reasons.append(QStringLiteral("param:") + key);
    }

    const QString zone = ability.param(QStringLiteral("EffectZone"), QStringLiteral("Battlefield")).trimmed();
    if (zone != QLatin1String("Battlefield")) {
        result.reasons.append(QStringLiteral("zone:") + zone);
    }

    const QString player = ability.param(QStringLiteral("ValidPlayer")).trimmed();
    if (player == QLatin1String("Opponent")) {
        result.opponentOnly = true;
    } else if (!player.isEmpty() && player != QLatin1String("Player")) {
        result.reasons.append(QStringLiteral("validPlayer:") + player);
    }

    const QString valid = ability.param(QStringLiteral("ValidCard")).trimmed();
    if (valid.isEmpty()) {
        result.reasons.append(QStringLiteral("valid:missing"));
    } else {
        result.valid = ValidSelector::parse(valid);
        for (const QString &part : result.valid.unsupported) {
            result.reasons.append(QStringLiteral("valid:") + part);
        }
    }
    return result;
}

} // namespace rules
