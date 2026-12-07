// RearrangeTopOfLibrary and RevealHand: the support side. The resolve side is game/effects/reveal_look_handler.cpp in
// the network library.
// RearrangeTopOfLibrary: the caster looks at the top N cards (a number up to kMaxLook) of their own library or a
// targeted player's and puts them back in any order, optionally shuffling instead (`MayShuffle$ True`). Having another
// player do the rearranging (`RearrangePlayer$`) stays manual and reports
// `param:RearrangeTopOfLibrary.RearrangePlayer`. RevealHand: the named players show their whole hand to everyone, or
// (`Look$ True`) only to the caster, and the cards can be remembered for the links after it. Imprinting, remembering
// the players, an optional reveal and the unless payment stay manual and report `param:RevealHand.<key>`.

#include "../count_expr.h"
#include "../effect_registry.h"

namespace rules
{

namespace
{

/// The most cards one look may cover (design approach, principle 8); a larger N stays manual.
constexpr int kMaxRearrange = 20;

QStringList checkRearrange(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars)
{
    static const QSet<QString> allowed = {"NumCards", "Defined", "ValidTgts", "MayShuffle"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    bool ok = false;
    const int n = ability.param(QStringLiteral("NumCards")).trimmed().toInt(&ok);
    // A count the server works out when the effect resolves (`X`, `Count$...`) is checked against the cap then.
    const CountExpr expr =
        (!ok && svars) ? CountExpr::parseAmount(ability.param(QStringLiteral("NumCards")), *svars) : CountExpr();
    if (!ok && expr.isSupported() && !expr.usesTarget()) {
        // computed at resolve time
    } else if (!ok || n < 1) {
        reasons.append(QStringLiteral("expr:RearrangeTopOfLibrary.NumCards"));
    } else if (n > kMaxRearrange) {
        reasons.append(QStringLiteral("cap:RearrangeTopOfLibrary.NumCards"));
    }
    if (!ability.has(QStringLiteral("ValidTgts")) && !ability.has(QStringLiteral("Defined"))) {
        reasons.append(QStringLiteral("targets:none"));
    }
    const QString shuffle = ability.param(QStringLiteral("MayShuffle")).trimmed();
    if (ability.has(QStringLiteral("MayShuffle")) && shuffle != QLatin1String("True") &&
        shuffle != QLatin1String("False")) {
        reasons.append(QStringLiteral("param:RearrangeTopOfLibrary.MayShuffle"));
    }
    reasons.removeDuplicates();
    return reasons;
}

QStringList checkRevealHand(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"Defined", "ValidTgts", "Look", "RememberRevealed", "IsCurse"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (!ability.has(QStringLiteral("ValidTgts")) && !ability.has(QStringLiteral("Defined"))) {
        reasons.append(QStringLiteral("targets:none"));
    }
    for (const char *key : {"Look", "RememberRevealed", "IsCurse"}) {
        const QString v = ability.param(QLatin1String(key)).trimmed();
        if (ability.has(QLatin1String(key)) && v != QLatin1String("True") && v != QLatin1String("False")) {
            reasons.append(QStringLiteral("param:RevealHand.%1").arg(QLatin1String(key)));
        }
    }
    // The common parameters the server would otherwise skip over: the reveal can't be declined or filtered by hand.
    for (const char *key : {"Optional", "RevealType", "PlayerTurn", "RememberTargets", "RememberRevealedPlayer"}) {
        if (ability.has(QLatin1String(key))) {
            reasons.append(QStringLiteral("param:RevealHand.%1").arg(QLatin1String(key)));
        }
    }
    // Forge's ImprintRevealed / RememberRevealedPlayer / RememberTargets / Optional / UnlessCost fall outside
    // `allowed`.
    reasons.removeDuplicates();
    return reasons;
}

} // namespace

void registerRearrangeTopChecks(EffectRegistry &registry)
{
    EffectCheck rearrange;
    rearrange.check = [](const ScriptAbility &ability, bool playerChosen) {
        return checkRearrange(ability, playerChosen, nullptr);
    };
    rearrange.checkWithSvars = checkRearrange;
    registry.add(QStringLiteral("RearrangeTopOfLibrary"), rearrange);
    EffectCheck reveal;
    reveal.check = checkRevealHand;
    registry.add(QStringLiteral("RevealHand"), reveal);
}

} // namespace rules
