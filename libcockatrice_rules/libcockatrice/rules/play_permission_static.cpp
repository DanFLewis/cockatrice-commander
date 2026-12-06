#include "play_permission_static.h"

#include "script_support.h"

#include <QRegularExpression>
#include <QSet>

namespace rules
{

PlayPermissionStatic PlayPermissionStatic::parse(const ScriptAbility &ability)
{
    PlayPermissionStatic result;
    if (!ability.isValid() || ability.kind != QLatin1String("Mode") || ability.api != QLatin1String("Continuous") ||
        !ability.has(QStringLiteral("MayPlay"))) {
        return result;
    }
    result.present = true;
    if (ability.param(QStringLiteral("MayPlay")).trimmed() != QLatin1String("True")) {
        result.reasons.append(QStringLiteral("mayplay:value"));
    }

    static const QSet<QString> allowed = {"Affected", "AffectedZone", "EffectZone", "MayPlay"};
    static const QSet<QString> condition = {"Condition", "CheckSVar", "SVarCompare", "IsPresent", "PresentCompare",
                                            "PresentZone"};
    for (const auto &[key, value] : ability.params) {
        Q_UNUSED(value);
        if (isIgnoredParam(key) || allowed.contains(key)) {
            continue;
        }
        if (key == QLatin1String("MayPlayWithoutManaCost")) {
            result.reasons.append(QStringLiteral("mayplay:without-mana-cost"));
        } else if (key == QLatin1String("MayPlayAltManaCost") || key == QLatin1String("MayPlayAlternativeCost") ||
                   key == QLatin1String("RaiseCost")) {
            result.reasons.append(QStringLiteral("mayplay:alt-cost"));
        } else if (key == QLatin1String("MayLookAt")) {
            result.reasons.append(QStringLiteral("mayplay:look-at"));
        } else if (key == QLatin1String("ValidSA")) {
            result.reasons.append(QStringLiteral("mayplay:valid-sa"));
        } else if (key == QLatin1String("MayPlayLimit")) {
            result.reasons.append(QStringLiteral("mayplay:limit"));
        } else if (condition.contains(key)) {
            result.reasons.append(QStringLiteral("mayplay:condition"));
        } else {
            result.reasons.append(QStringLiteral("mayplay:param.") + key);
        }
    }

    result.zone = ability.param(QStringLiteral("AffectedZone")).trimmed();
    if (result.zone != QLatin1String("Graveyard") && result.zone != QLatin1String("Exile") &&
        result.zone != QLatin1String("Library")) {
        result.reasons.append(QStringLiteral("mayplay:zone.") + (result.zone.isEmpty() ? QStringLiteral("none") : result.zone));
    }
    result.effectZone = ability.param(QStringLiteral("EffectZone"), QStringLiteral("Battlefield")).trimmed();
    if (result.effectZone != QLatin1String("Battlefield") && result.effectZone != QLatin1String("Graveyard") &&
        result.effectZone != QLatin1String("Exile") && result.effectZone != QLatin1String("All")) {
        result.reasons.append(QStringLiteral("mayplay:effect-zone.") + result.effectZone);
    }

    QString selector = ability.param(QStringLiteral("Affected")).trimmed();
    if (selector.isEmpty()) {
        result.reasons.append(QStringLiteral("mayplay:no-affected"));
        return result;
    }
    // TopLibrary is a position, not a type: every alternative must carry it for the permission to be top-only.
    int withTop = 0;
    QStringList alternatives = selector.split(QLatin1Char(','));
    static const QRegularExpression afterDot(QStringLiteral("\\.TopLibrary\\+"));
    static const QRegularExpression plusTop(QStringLiteral("\\+TopLibrary"));
    static const QRegularExpression onlyTop(QStringLiteral("\\.TopLibrary$"));
    for (QString &alt : alternatives) {
        if (alt.contains(QLatin1String("TopLibrary"))) {
            ++withTop;
            alt.replace(afterDot, QStringLiteral("."));
            alt.replace(plusTop, QString());
            alt.replace(onlyTop, QString());
        }
    }
    result.topOnly = withTop > 0 && withTop == alternatives.size();
    if (withTop > 0 && !result.topOnly) {
        result.reasons.append(QStringLiteral("mayplay:top-library-mixed"));
    }
    if (result.zone == QLatin1String("Library") && !result.topOnly) {
        result.reasons.append(QStringLiteral("mayplay:library-not-top"));
    }
    result.affected = ValidSelector::parse(alternatives.join(QLatin1Char(',')));
    for (const QString &part : result.affected.unsupported) {
        result.reasons.append(QStringLiteral("valid:") + part);
    }
    return result;
}

} // namespace rules
