// Discover N: the support side. The resolve side is game/effects/discover_handler.cpp in the network library.
// The caster exiles cards from the top of their own library until they exile a nonland card with mana value N or
// less, then casts it without paying its mana cost or puts it into their hand; the other exiled cards go to the bottom
// of the library in a random order. N is a plain integer; a computed N (`X`, a spell's mana value) stays manual, as does
// any other player's library.

#include "../effect_registry.h"

#include <QSet>

namespace rules
{

namespace
{

QStringList checkDiscover(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Num", "Defined"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    bool ok = false;
    const int n = ability.param(QStringLiteral("Num"), QStringLiteral("1")).trimmed().toInt(&ok);
    if (!ok || n < 0) {
        reasons.append(QStringLiteral("expr:Discover.Num"));
    }
    if (ability.param(QStringLiteral("Defined"), QStringLiteral("You")).trimmed() != QLatin1String("You")) {
        reasons.append(QStringLiteral("discover:player"));
    }
    return reasons;
}

} // namespace

void registerDiscoverChecks(EffectRegistry &registry)
{
    EffectCheck discover;
    discover.check = checkDiscover;
    discover.changesHand = true;
    discover.changesBoard = true;
    registry.add(QStringLiteral("Discover"), discover);
}

} // namespace rules
