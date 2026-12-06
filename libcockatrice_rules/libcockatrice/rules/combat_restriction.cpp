#include "combat_restriction.h"

#include <QSet>

#include "script_support.h"

namespace rules
{

namespace
{

/// Parses the selector in @p key (or Card when absent) and records why it can't be used.
ValidSelector selectorParam(const ScriptAbility &ability, const QString &key, QStringList &reasons)
{
    const ValidSelector selector =
        ValidSelector::parse(ability.has(key) ? ability.param(key).trimmed() : QStringLiteral("Card"));
    for (const QString &part : selector.unsupported) {
        reasons.append(QStringLiteral("selector:") + part);
    }
    return selector;
}

bool parseCount(const ScriptAbility &ability, const QString &key, int &value, QStringList &reasons)
{
    bool ok = false;
    value = ability.param(key).trimmed().toInt(&ok);
    if (!ok || value < 0) {
        reasons.append(QStringLiteral("count:") + ability.param(key));
    }
    return ok;
}

} // namespace

CombatRestriction CombatRestriction::parse(const ScriptAbility &ability)
{
    CombatRestriction result;
    if (!ability.isValid() || ability.kind != QLatin1String("Mode")) {
        return result;
    }
    // Which parameter names the attacker and the blocker, and the other keys each mode understands.
    QString attackerKey;
    QString blockerKey;
    QSet<QString> allowed = {"EffectZone"};
    QString mode = ability.api;
    if (mode.contains(QLatin1Char(','))) {
        // Combined statics: `CantAttack,CantBlock` (+ CantBeActivated / CantCrew / CantTransform). Only the
        // combat modes are enforced; the others stay manual.
        const QStringList modes = mode.split(QLatin1Char(','), Qt::SkipEmptyParts);
        const bool attack = modes.contains(QLatin1String("CantAttack"));
        const bool block = modes.contains(QLatin1String("CantBlock"));
        if (attack || block) {
            for (const QString &part : modes) {
                if (part == QLatin1String("CantBeActivated") || part == QLatin1String("CantCrew") ||
                    part == QLatin1String("CantTransform")) {
                    result.manualModes.append(part);
                } else if (part != QLatin1String("CantAttack") && part != QLatin1String("CantBlock")) {
                    result.reasons.append(QStringLiteral("mode:") + part);
                }
            }
            mode = attack ? QStringLiteral("CantAttack") : QStringLiteral("CantBlock");
            result.alsoCantBlock = attack && block;
            if (!result.manualModes.isEmpty()) {
                allowed |= {"ValidSA", "AffectedZone"};
            }
        }
    }
    if (mode == QLatin1String("CantBlockBy")) {
        result.kind = CantBeBlocked;
        attackerKey = QStringLiteral("ValidAttacker");
        blockerKey = QStringLiteral("ValidBlocker");
        allowed |= {"ValidAttacker", "ValidBlocker"};
    } else if (mode == QLatin1String("CantAttack")) {
        result.kind = CantAttack;
        attackerKey = QStringLiteral("ValidCard");
        allowed |= {"ValidCard", "Target"};
        if (result.alsoCantBlock) {
            blockerKey = QStringLiteral("ValidCard");
        }
    } else if (mode == QLatin1String("CantBlock")) {
        result.kind = CantBlock;
        blockerKey = QStringLiteral("ValidCard");
        allowed.insert(QStringLiteral("ValidCard"));
    } else if (mode == QLatin1String("MustAttack")) {
        result.kind = MustAttack;
        attackerKey = QStringLiteral("ValidCreature");
        allowed.insert(QStringLiteral("ValidCreature"));
    } else if (mode == QLatin1String("CantAttackUnless")) {
        result.kind = AttackCost;
        attackerKey = QStringLiteral("ValidCard");
        allowed |= {"ValidCard", "Cost", "Target"};
    } else if (mode == QLatin1String("MinMaxBlocker")) {
        result.kind = BlockerCount;
        attackerKey = QStringLiteral("ValidCard");
        allowed |= {"ValidCard", "Min", "Max"};
    } else if (mode == QLatin1String("CanAttackDefender")) {
        result.kind = IgnoreDefender;
        attackerKey = QStringLiteral("ValidCard");
        allowed.insert(QStringLiteral("ValidCard"));
    } else {
        return result;
    }

    for (const auto &[key, value] : ability.params) {
        if (isIgnoredParam(key) || key == QLatin1String("Secondary") || allowed.contains(key)) {
            continue;
        }
        result.reasons.append(QStringLiteral("param:") + key);
    }
    // A static from the command zone (an emblem or effect) is as active as one on the battlefield.
    const QString zone = ability.param(QStringLiteral("EffectZone"), QStringLiteral("Battlefield")).trimmed();
    if (zone != QLatin1String("Battlefield") && zone != QLatin1String("Command")) {
        result.reasons.append(QStringLiteral("zone:") + zone);
    }

    if (!attackerKey.isEmpty()) {
        result.attacker = selectorParam(ability, attackerKey, result.reasons);
    }
    if (!blockerKey.isEmpty()) {
        result.blocker = selectorParam(ability, blockerKey, result.reasons);
    }
    if (ability.has(QStringLiteral("Target"))) {
        result.defender = ability.param(QStringLiteral("Target")).trimmed();
        const QStringList parts = result.defender.split(QLatin1Char(','), Qt::SkipEmptyParts);
        if (parts.isEmpty()) {
            result.reasons.append(QStringLiteral("defender:"));
        }
        for (const QString &rawPart : parts) {
            const QString part = rawPart.trimmed();
            if (part == QLatin1String("You")) {
                result.defenderMask |= ControllerPlayer;
            } else if (part == QLatin1String("Planeswalker.YouCtrl")) {
                result.defenderMask |= ControllerPlaneswalker;
            } else if (part == QLatin1String("Permanent.YouCtrl")) {
                result.defenderMask |= ControllerPermanent;
            } else {
                result.reasons.append(QStringLiteral("defender:") + part);
            }
        }
    }
    if (result.kind == AttackCost) {
        result.hasCost = ability.has(QStringLiteral("Cost"));
        if (result.hasCost) {
            result.cost = Cost::parse(ability.param(QStringLiteral("Cost")));
            result.reasons.append(result.cost.unknownTokens.isEmpty() ? QStringList()
                                                                      : QStringList{QStringLiteral("cost:unknown")});
        } else {
            result.reasons.append(QStringLiteral("cost:missing"));
        }
    }
    if (result.kind == BlockerCount) {
        result.hasMin = ability.has(QStringLiteral("Min"));
        result.hasMax = ability.has(QStringLiteral("Max"));
        if (result.hasMin) {
            parseCount(ability, QStringLiteral("Min"), result.minBlockers, result.reasons);
        }
        if (result.hasMax) {
            parseCount(ability, QStringLiteral("Max"), result.maxBlockers, result.reasons);
        }
        if (!result.hasMin && !result.hasMax) {
            result.reasons.append(QStringLiteral("count:missing"));
        }
    }
    return result;
}

} // namespace rules
