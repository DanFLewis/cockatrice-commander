// DigUntil: the support side. The resolve side is game/effects/dig_until_handler.cpp in the network library.
// The caster reveals cards from the top of their own library until one matches `Valid$`; that card goes to the hand,
// the battlefield or exile, and the other revealed cards go to the bottom of the library (in a random order when the
// script says so, otherwise in an order the caster picks), the graveyard or exile. A card that says "reveal" shows its
// cards to everyone, so these cards are public. `RememberFound$` / `RememberRevealed$` feed `Defined$ Remembered`.
// Another player's library, several cards (`Amount$`), `NoMoveRevealed$`, imprinting, control changes and the other
// destinations stay manual and report `param:` / `dig:` reasons.

#include "../effect_registry.h"
#include "../valid_selector.h"

#include <QSet>

namespace rules
{

namespace
{

QStringList checkDigUntil(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Valid",          "ValidDescription", "FoundDestination", "RevealedDestination",
                                          "RevealedLibraryPosition", "RevealRandomOrder", "RememberFound",
                                          "RememberRevealed", "Amount",        "Defined"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    const QString defined = ability.param(QStringLiteral("Defined"), QStringLiteral("You")).trimmed();
    if (defined != QLatin1String("You")) {
        reasons.append(QStringLiteral("dig:player")); // another player's library: not yet
    }
    if (ability.has(QStringLiteral("Amount")) && ability.param(QStringLiteral("Amount")).trimmed() != QLatin1String("1")) {
        reasons.append(QStringLiteral("dig:amount"));
    }
    if (ability.has(QStringLiteral("Valid"))) {
        for (const QString &part : ValidSelector::parse(ability.param(QStringLiteral("Valid"))).unsupported) {
            reasons.append(QStringLiteral("valid:") + part);
        }
    }
    const QString found = ability.param(QStringLiteral("FoundDestination"), QStringLiteral("Hand")).trimmed();
    if (found != QLatin1String("Hand") && found != QLatin1String("Battlefield") && found != QLatin1String("Exile")) {
        reasons.append(QStringLiteral("dig:found-destination"));
    }
    const QString rest = ability.param(QStringLiteral("RevealedDestination"), QStringLiteral("Library")).trimmed();
    if (rest != QLatin1String("Library") && rest != QLatin1String("Graveyard") && rest != QLatin1String("Exile")) {
        reasons.append(QStringLiteral("dig:revealed-destination"));
    }
    if (rest == QLatin1String("Library") &&
        ability.param(QStringLiteral("RevealedLibraryPosition"), QStringLiteral("-1")).trimmed() != QLatin1String("-1")) {
        reasons.append(QStringLiteral("dig:library-position")); // only the bottom
    }
    for (const QString &key : {QStringLiteral("RevealRandomOrder"), QStringLiteral("RememberFound"),
                               QStringLiteral("RememberRevealed")}) {
        if (ability.has(key) && ability.param(key).trimmed() != QLatin1String("True")) {
            reasons.append(QStringLiteral("param:DigUntil.") + key);
        }
    }
    return reasons;
}

} // namespace

void registerDigUntilChecks(EffectRegistry &registry)
{
    EffectCheck dig;
    dig.check = checkDigUntil;
    dig.changesHand = true;
    dig.changesBoard = true;
    registry.add(QStringLiteral("DigUntil"), dig);
}

} // namespace rules
