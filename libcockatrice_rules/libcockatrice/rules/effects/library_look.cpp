// Scry, Surveil and Dig: the support side. The resolve side is game/effects/library_look_handler.cpp in the network library.
// Each looks at the top N cards of a library and lets the looking player order or pick among them through the prompt
// protocol. Only the plain shapes are automated: N is a number up to kMaxLook; Dig takes a number of cards (those
// matching `ChangeValid$` when given) to hand or graveyard and puts the rest on the bottom. A Dig that doesn't say
// `NoReveal$ True` shows the cards it takes (the notice names them); with it they stay private. `RevealedDestination`,
// `Reveal$` variants, random order and the other destinations stay manual and report `param:Dig.<key>` or `dig:<why>`.

#include "../effect_registry.h"
#include "../valid_selector.h"

namespace rules
{

namespace
{

/// The most cards one look may cover (design approach, principle 8); a larger N stays manual.
constexpr int kMaxLook = 20;

/// Reports `expr:` for a value that is not a plain number, and `cap:` for one over the look cap.
void checkCount(const ScriptAbility &ability, const QString &key, QStringList &reasons, int minimum = 1)
{
    bool ok = false;
    const int value = ability.param(key).trimmed().toInt(&ok);
    if (!ok || value < minimum) {
        reasons.append(QStringLiteral("expr:%1.%2").arg(ability.api, key));
    } else if (value > kMaxLook) {
        reasons.append(QStringLiteral("cap:%1.%2").arg(ability.api, key));
    }
}

QStringList checkScry(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ScryNum", "Defined"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    checkCount(ability, QStringLiteral("ScryNum"), reasons);
    return reasons;
}

QStringList checkSurveil(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Amount", "Defined"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    checkCount(ability, QStringLiteral("Amount"), reasons);
    return reasons;
}

QStringList checkDig(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"DigNum", "ChangeNum", "NoReveal", "ChangeValid", "DestinationZone", "Defined"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    checkCount(ability, QStringLiteral("DigNum"), reasons);
    // `All` takes every card looked at and `Any` lets the player take any number of them (both bounded by DigNum).
    const QString changeNum = ability.param(QStringLiteral("ChangeNum")).trimmed();
    if (ability.has(QStringLiteral("ChangeNum")) && changeNum != QLatin1String("All") && changeNum != QLatin1String("Any")) {
        checkCount(ability, QStringLiteral("ChangeNum"), reasons);
    }
    if (ability.has(QStringLiteral("ChangeValid"))) {
        for (const QString &part : ValidSelector::parse(ability.param(QStringLiteral("ChangeValid"))).unsupported) {
            reasons.append(QStringLiteral("valid:") + part);
        }
    }
    // Without NoReveal$ the picked cards are shown to everyone: the notice names them (a Dig that says nothing about
    // revealing is public; one with NoReveal$ True stays private to the looker).
    const QString destination = ability.param(QStringLiteral("DestinationZone"), QStringLiteral("Hand")).trimmed();
    if (destination != QLatin1String("Hand") && destination != QLatin1String("Graveyard")) {
        reasons.append(QStringLiteral("dig:destination"));
    }
    return reasons;
}

} // namespace

void registerLibraryLookChecks(EffectRegistry &registry)
{
    EffectCheck scry;
    scry.check = checkScry;
    registry.add(QStringLiteral("Scry"), scry);
    EffectCheck surveil;
    surveil.check = checkSurveil;
    registry.add(QStringLiteral("Surveil"), surveil);
    EffectCheck dig;
    dig.check = checkDig;
    dig.changesHand = true; // the picked cards go to the hand, so a later Discard pick can't be asked up front
    registry.add(QStringLiteral("Dig"), dig);
}

} // namespace rules
