// Venture: the support side. The resolve side is game/effects/venture_handler.cpp in the network library.
//
// "Venture into the dungeon" takes no parameters beyond `Defined$ You`. The dungeons themselves are token scripts
// (K:Dungeon lists the rooms); the server picks or advances the dungeon and puts the room's ability on the stack.

#include "../effect_registry.h"

namespace rules
{

namespace
{

QStringList checkVenture(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars)
{
    QStringList reasons = checkLinkParams(ability, {"Defined"}, playerChosen, svars);
    const QString defined = ability.param(QStringLiteral("Defined")).trimmed();
    if (!defined.isEmpty() && defined != QLatin1String("You")) {
        reasons.append(QStringLiteral("defined:Venture.%1").arg(defined));
    }
    return reasons;
}

} // namespace

void registerVentureChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = [](const ScriptAbility &ability, bool playerChosen) {
        return checkVenture(ability, playerChosen, nullptr);
    };
    check.checkWithSvars = checkVenture;
    registry.add(QStringLiteral("Venture"), check);

    // RING-TEMPTS: "The Ring tempts you" takes no parameters beyond `Defined$ You`, like Venture.
    EffectCheck ring;
    ring.check = [](const ScriptAbility &ability, bool playerChosen) {
        return checkVenture(ability, playerChosen, nullptr);
    };
    ring.checkWithSvars = checkVenture;
    registry.add(QStringLiteral("RingTemptsYou"), ring);
}

} // namespace rules
