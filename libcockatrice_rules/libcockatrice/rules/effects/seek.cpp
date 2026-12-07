// Seek: the support side. The resolve side is game/effects/seek_handler.cpp in the network library.
// The caster puts Num (default 1) random cards from their own library that match `Type$` into their hand. Only the
// plain shape is automated: an integer (or X) amount, one selector the server can read, `RememberFound$`. Another
// player's library, `DefinedCards$` and the several-selector `Types$` form stay manual.

#include "../count_expr.h"
#include "../effect_registry.h"
#include "../valid_selector.h"
#include "seek_make_card.h"

namespace rules
{

namespace
{

QStringList checkSeek(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars)
{
    static const QSet<QString> allowed = {"Num", "Type", "RememberFound", "Defined"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen, svars);
    if (ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:Seek"));
    }
    const QString defined = ability.param(QStringLiteral("Defined"), QStringLiteral("You")).trimmed();
    if (defined != QLatin1String("You")) {
        reasons.append(QStringLiteral("seek:player"));
    }
    const bool hasX = svars && svars->contains(QStringLiteral("X")) &&
                      CountExpr::parseAmount(QStringLiteral("X"), *svars).isSupported();
    if (ability.has(QStringLiteral("Num"))) {
        const QString num = ability.param(QStringLiteral("Num")).trimmed();
        bool ok = false;
        const int n = num.toInt(&ok);
        if (!(ok && n >= 1 && n <= 100) && !(num == QLatin1String("X") && hasX)) {
            reasons.append(QStringLiteral("expr:Seek.Num"));
        }
    }
    if (ability.has(QStringLiteral("Type"))) {
        for (const QString &part : ValidSelector::parse(ability.param(QStringLiteral("Type")), hasX).unsupported) {
            reasons.append(QStringLiteral("valid:") + part);
        }
    }
    return reasons;
}

} // namespace

void registerSeekChecks(EffectRegistry &registry)
{
    EffectCheck seek;
    seek.checkWithSvars = checkSeek;
    seek.check = [](const ScriptAbility &ability, bool playerChosen) {
        return checkSeek(ability, playerChosen, nullptr);
    };
    seek.changesHand = true;
    registry.add(QStringLiteral("Seek"), seek);
}

} // namespace rules
