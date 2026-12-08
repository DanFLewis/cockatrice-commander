#include "combat_restriction.h"

#include <QSet>

#include "script_support.h"

namespace rules
{

namespace
{

/// Parses the selector in @p key (or Card when absent) and records why it can't be used.
ValidSelector selectorParam(const ScriptAbility &ability, const QString &key, QStringList &reasons, bool allowX = false)
{
    const ValidSelector selector =
        ValidSelector::parse(ability.has(key) ? ability.param(key).trimmed() : QStringLiteral("Card"), allowX, allowX);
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

CombatRestriction CombatRestriction::fromHiddenKeyword(const QString &keywordText, const ValidSelector &affected)
{
    CombatRestriction result;
    const QString text = keywordText.trimmed();
    if (text == QLatin1String("CARDNAME can't block.")) {
        result.kind = CantBlock;
        result.blocker = affected;
    } else if (text == QLatin1String("CARDNAME can't attack.")) {
        result.kind = CantAttack;
        result.attacker = affected;
    } else if (text == QLatin1String("CARDNAME can't attack or block.")) {
        result.kind = CantAttack;
        result.attacker = affected;
        result.blocker = affected;
        result.alsoCantBlock = true;
    } else {
        return result;
    }
    for (const QString &part : affected.unsupported) {
        result.reasons.append(QStringLiteral("selector:") + part);
    }
    return result;
}

QStringList CombatRestriction::unreadableX(const QMap<QString, QString> &svars) const
{
    QStringList out;
    for (const ValidSelector *selector : {&attacker, &blocker}) {
        if (selector->usesX() && svars.value(selector->xVar).trimmed() != QLatin1String("Count$CardPower")) {
            out.append(QStringLiteral("x:") + selector->xVar);
        }
    }
    return out;
}

CombatRestriction CombatRestriction::parse(const ScriptAbility &ability)
{
    CombatRestriction result;
    if (!ability.isValid() || ability.kind != QLatin1String("Mode")) {
        return result;
    }
    if (ability.api == QLatin1String("Continuous") && ability.has(QStringLiteral("AddHiddenKeyword"))) {
        // HIDDEN-KW: a static that only grants a combat-restricting hidden keyword. Anything else it also does
        // (power, keywords, ...) stays with the other parsers.
        for (const auto &[key, value] : ability.params) {
            if (key.startsWith(QLatin1String("Add")) || key.startsWith(QLatin1String("Remove")) ||
                key.startsWith(QLatin1String("Set")) || key == QLatin1String("GainControl") ||
                key == QLatin1String("CharacteristicDefining")) {
                if (key != QLatin1String("AddHiddenKeyword")) {
                    return result;
                }
            }
        }
        result = fromHiddenKeyword(ability.param(QStringLiteral("AddHiddenKeyword")),
                                   ValidSelector::parse(ability.param(QStringLiteral("Affected")).trimmed()));
        if (result.kind == None) {
            return result;
        }
        static const QSet<QString> allowed = {"Affected", "AffectedZone", "AddHiddenKeyword", "EffectZone"};
        for (const auto &[key, value] : ability.params) {
            if (!isIgnoredParam(key) && key != QLatin1String("Secondary") && !allowed.contains(key)) {
                result.reasons.append(QStringLiteral("param:") + key);
            }
        }
        const QString affectedZone = ability.param(QStringLiteral("AffectedZone"), QStringLiteral("Battlefield")).trimmed();
        if (!ability.has(QStringLiteral("Affected")) || affectedZone != QLatin1String("Battlefield")) {
            result.reasons.append(QStringLiteral("param:Affected"));
        }
        const QString zone = ability.param(QStringLiteral("EffectZone"), QStringLiteral("Battlefield")).trimmed();
        if (zone != QLatin1String("Battlefield") && zone != QLatin1String("Command")) {
            result.reasons.append(QStringLiteral("zone:") + zone);
        }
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
        allowed |= {"ValidCreature", "MustAttack"};
    } else if (mode == QLatin1String("MustBlock")) {
        result.kind = MustBlock;
        blockerKey = QStringLiteral("ValidCreature");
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

    // The gate: CheckSVar/IsPresent/Condition ... the server evaluates it at declare time.
    result.condition = StaticCondition::parseParams(ability);
    if (result.condition.conditional) {
        result.reasons.append(result.condition.reasons);
        allowed |= {"IsPresent", "PresentCompare", "PresentZone", "CheckSVar", "SVarCompare", "Condition"};
    }
    if (result.kind == CantAttack) {
        allowed.insert(QStringLiteral("UnlessDefender"));
    }
    for (const auto &[key, value] : ability.params) {
        if (isIgnoredParam(key) || key == QLatin1String("Secondary") || allowed.contains(key)) {
            continue;
        }
        if (result.condition.conditional && result.condition.reasons.contains(QStringLiteral("param:") + key)) {
            continue; // already named by the condition
        }
        result.reasons.append(QStringLiteral("param:") + key);
    }
    if (ability.has(QStringLiteral("UnlessDefender")) && result.kind == CantAttack) {
        const QStringList parts = ability.param(QStringLiteral("UnlessDefender")).split(QLatin1Char(','), Qt::SkipEmptyParts);
        if (parts.isEmpty()) {
            result.reasons.append(QStringLiteral("unless:"));
        }
        for (const QString &rawPart : parts) {
            DefenderTest test;
            QString part = rawPart.trimmed();
            if (part.startsWith(QLatin1Char('!'))) {
                test.negate = true;
                part = part.mid(1);
            }
            if (part == QLatin1String("isMonarch")) {
                test.test = DefenderTest::Monarch;
            } else if (part == QLatin1String("IsPoisoned")) {
                test.test = DefenderTest::Poisoned;
            } else if (part == QLatin1String("hasFewerCreaturesInPlayThanYou")) {
                test.test = DefenderTest::FewerCreatures;
            } else if (part == QLatin1String("hasFewerLandsInPlayThanYou")) {
                test.test = DefenderTest::FewerLands;
            } else if (part.startsWith(QLatin1String("controls")) && part.size() > 8) {
                test.test = DefenderTest::Controls;
                test.selector = ValidSelector::parse(part.mid(8));
                if (!test.selector.unsupported.isEmpty()) {
                    result.reasons.append(QStringLiteral("unless:") + part);
                }
            } else {
                result.reasons.append(QStringLiteral("unless:") + part);
                continue;
            }
            result.unlessDefender.append(test);
        }
    }
    // A static from the command zone (an emblem or effect) is as active as one on the battlefield.
    const QString zone = ability.param(QStringLiteral("EffectZone"), QStringLiteral("Battlefield")).trimmed();
    if (zone != QLatin1String("Battlefield") && zone != QLatin1String("Command")) {
        result.reasons.append(QStringLiteral("zone:") + zone);
    }

    if (!attackerKey.isEmpty()) {
        result.attacker = selectorParam(ability, attackerKey, result.reasons, result.kind == CantBeBlocked);
    }
    if (!blockerKey.isEmpty()) {
        result.blocker = selectorParam(ability, blockerKey, result.reasons, result.kind == CantBeBlocked);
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
    if (result.kind == MustAttack && ability.has(QStringLiteral("MustAttack"))) {
        // "attacks you if able": only the controller; a remembered or chosen player stays manual.
        result.defender = ability.param(QStringLiteral("MustAttack")).trimmed();
        if (result.defender == QLatin1String("You")) {
            result.defenderMask = ControllerPlayer;
        } else {
            result.reasons.append(QStringLiteral("defender:") + result.defender);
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
