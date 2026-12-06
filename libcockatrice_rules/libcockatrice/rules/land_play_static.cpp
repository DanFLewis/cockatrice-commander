#include "land_play_static.h"

#include "script_support.h"

#include <QSet>

namespace rules
{

LandPlayStatic LandPlayStatic::parse(const ScriptAbility &ability)
{
    LandPlayStatic result;
    if (!ability.isValid() || ability.kind != QLatin1String("Mode") || ability.api != QLatin1String("Continuous") ||
        !ability.has(QStringLiteral("AdjustLandPlays"))) {
        return result;
    }
    result.present = true;
    const QString raw = ability.param(QStringLiteral("AdjustLandPlays")).trimmed();
    if (raw == QLatin1String("Unlimited")) {
        result.unlimited = true;
    } else {
        bool ok = false;
        const int n = raw.toInt(&ok);
        if (ok && n >= 0) {
            result.extra = n;
        } else {
            result.reasons.append(QStringLiteral("land-plays:amount.") + raw);
        }
    }

    static const QSet<QString> allowed = {"Affected", "EffectZone", "AdjustLandPlays"};
    for (const auto &[key, value] : ability.params) {
        Q_UNUSED(value);
        if (isIgnoredParam(key) || key == QLatin1String("Secondary") || allowed.contains(key)) {
            continue;
        }
        result.reasons.append(QStringLiteral("static-param:Continuous.") + key);
    }
    const QString zone = ability.param(QStringLiteral("EffectZone"), QStringLiteral("Battlefield")).trimmed();
    if (zone != QLatin1String("Battlefield")) {
        result.reasons.append(QStringLiteral("zone:Continuous.EffectZone.") + zone);
    }
    const QString affected = ability.param(QStringLiteral("Affected")).trimmed();
    result.target = ValidSelector::parsePlayerWord(affected);
    if (result.target == ValidSelector::PlayerWord::None) {
        result.reasons.append(QStringLiteral("valid:") + affected);
    }
    return result;
}

} // namespace rules
