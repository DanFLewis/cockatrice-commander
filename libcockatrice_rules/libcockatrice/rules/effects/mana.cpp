// Mana (SP$ Mana / DB$ Mana): the support side. The resolve side is game/effects/mana_handler.cpp in the network
// library. The spell's or trigger's controller adds fixed mana to their pool, or mana of one chosen colour
// (`Produced$ Any`, picked through a prompt, amount computed as for any other effect); restricted or persistent
// mana, mana for another player and conditions stay manual.

#include "../count_expr.h"
#include "../effect_registry.h"

namespace rules
{

namespace
{

QStringList checkMana(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars)
{
    static const QSet<QString> allowed = {"Produced"};
    ScriptAbility rest = ability;
    rest.params.removeIf([](const QPair<QString, QString> &pair) {
        return pair.first == QLatin1String("Amount") || pair.first == QLatin1String("Defined");
    });
    QStringList reasons = checkLinkParams(rest, allowed, playerChosen);
    const QStringList tokens = ability.param(QStringLiteral("Produced")).trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    // `Produced$ Any`: the player picks one colour and all of the mana is that colour.
    bool fixed = !tokens.isEmpty();
    if (tokens != QStringList{QStringLiteral("Any")}) {
        for (const QString &t : tokens) {
            fixed = fixed && t.size() == 1 && QStringLiteral("WUBRGC").contains(t);
        }
    }
    if (!fixed) {
        reasons.append(QStringLiteral("mana-produced:%1").arg(ability.param(QStringLiteral("Produced")).trimmed()));
    }
    const QString amount = ability.param(QStringLiteral("Amount"), QStringLiteral("1")).trimmed();
    bool isInt = false;
    const int n = amount.toInt(&isInt);
    if (isInt) {
        if (n < 0 || (tokens.size() > 1 && n != 1)) {
            reasons.append(QStringLiteral("mana-amount:%1").arg(amount));
        }
    } else if (tokens.size() > 1 || !svars || !CountExpr::parseAmount(amount, *svars).isSupported()) {
        reasons.append(QStringLiteral("expr:Mana.Amount"));
    }
    if (ability.has(QStringLiteral("Defined")) && ability.param(QStringLiteral("Defined")).trimmed() != QLatin1String("You")) {
        reasons.append(QStringLiteral("defined:Mana"));
    }
    return reasons;
}

} // namespace

void registerManaChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = [](const ScriptAbility &ability, bool playerChosen) { return checkMana(ability, playerChosen, nullptr); };
    check.checkWithSvars = checkMana;
    registry.add(QStringLiteral("Mana"), check);
}

} // namespace rules
