// Play: the support side. The resolve side is game/effects/play_handler.cpp in the network library.
// Casts (or copies and casts) remembered card(s) without paying their mana costs by putting them (or token copies)
// onto the controller's stack for normal resolution.

#include "../effect_registry.h"
#include "../valid_selector.h"

#include <QSet>

namespace rules
{

namespace
{

bool validPlayZones(const QString &text)
{
    static const QSet<QString> zones = {"Exile", "Graveyard", "Hand", "Library"};
    const QStringList parts = text.trimmed().split(QLatin1Char(','), Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        return false;
    }
    for (const QString &part : parts) {
        if (!zones.contains(part.trimmed())) {
            return false;
        }
    }
    return true;
}

bool validPlaySA(const QString &text)
{
    static const QSet<QString> allowed = {"Spell", "Instant", "Sorcery", "Creature", "Enchantment", "Artifact",
                                          "Planeswalker", "Battle", "Kindred"};
    const QStringList parts = text.trimmed().split(QLatin1Char(','), Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        return false;
    }
    for (const QString &part : parts) {
        if (!allowed.contains(part.trimmed())) {
            return false;
        }
    }
    return true;
}

QStringList checkPlay(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars)
{
    static const QSet<QString> allowed = {"WithoutManaCost", "Controller", "CopyCard", "Defined",
                                          "Valid",           "ValidZone",  "ValidSA",  "Amount",
                                          "SuspendCast"};
    // KW-SUSPEND: the face's SVars let a ConditionCheckSVar$ gate (the suspend cast's "last counter removed") be read.
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen, svars);
    // Defined$ Remembered is validated below rather than as a player name.
    reasons.removeAll(QStringLiteral("defined:Play.Remembered"));
    // Amount$ All is validated below rather than as an integer.
    if (ability.param(QStringLiteral("Amount")).trimmed() == QLatin1String("All")) {
        reasons.removeAll(QStringLiteral("expr:Play.Amount"));
    }

    if (ability.param(QStringLiteral("WithoutManaCost")).trimmed() != QLatin1String("True")) {
        reasons.append(QStringLiteral("param:Play.WithoutManaCost"));
    }
    if (ability.has(QStringLiteral("Controller")) &&
        ability.param(QStringLiteral("Controller")).trimmed() != QLatin1String("You")) {
        reasons.append(QStringLiteral("param:Play.Controller"));
    }
    // KW-SUSPEND: the synthetic flag CardScript::parse writes on the suspend cast; it marks the card for haste.
    if (ability.has(QStringLiteral("SuspendCast")) &&
        ability.param(QStringLiteral("SuspendCast")).trimmed() != QLatin1String("True")) {
        reasons.append(QStringLiteral("param:Play.SuspendCast"));
    }
    if (ability.has(QStringLiteral("CopyCard"))) {
        const QString val = ability.param(QStringLiteral("CopyCard")).trimmed();
        if (val != QLatin1String("True") && val != QLatin1String("False")) {
            reasons.append(QStringLiteral("param:Play.CopyCard"));
        }
    }

    const bool hasDefined = ability.has(QStringLiteral("Defined"));
    const bool hasValid = ability.has(QStringLiteral("Valid"));
    if (hasDefined && hasValid) {
        reasons.append(QStringLiteral("param:Play.source"));
    } else if (hasDefined) {
        const QString defined = ability.param(QStringLiteral("Defined")).trimmed();
        if (defined == QLatin1String("Self")) {
            reasons.removeAll(QStringLiteral("defined:Play.Self")); // PLAY-SELF: the source card, wherever it sits
        } else if (defined != QLatin1String("Remembered")) {
            reasons.append(QStringLiteral("defined:Play.") + ability.param(QStringLiteral("Defined")).trimmed());
        }
    } else if (hasValid) {
        const QString valid = ability.param(QStringLiteral("Valid")).trimmed();
        const ValidSelector sel = ValidSelector::parse(valid);
        if (!sel.isSupported() || !valid.contains(QLatin1String("IsRemembered"))) {
            reasons.append(QStringLiteral("param:Play.Valid"));
        }
    } else {
        reasons.append(QStringLiteral("param:Play.source"));
    }

    if (ability.has(QStringLiteral("ValidZone")) && !validPlayZones(ability.param(QStringLiteral("ValidZone")))) {
        reasons.append(QStringLiteral("param:Play.ValidZone"));
    }
    if (ability.has(QStringLiteral("ValidSA")) && !validPlaySA(ability.param(QStringLiteral("ValidSA")))) {
        reasons.append(QStringLiteral("param:Play.ValidSA"));
    }
    if (ability.has(QStringLiteral("Amount"))) {
        const QString amt = ability.param(QStringLiteral("Amount")).trimmed();
        bool ok = false;
        const int n = amt.toInt(&ok);
        if (amt != QLatin1String("All") && (!ok || n < 1)) {
            reasons.append(QStringLiteral("expr:Play.Amount"));
        }
    }

    reasons.removeDuplicates();
    return reasons;
}

} // namespace

void registerPlayChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = [](const ScriptAbility &ability, bool playerChosen) { return checkPlay(ability, playerChosen, nullptr); };
    check.checkWithSvars = checkPlay;
    check.changesHand = true;
    check.changesBoard = true;
    registry.add(QStringLiteral("Play"), check);
}

} // namespace rules
