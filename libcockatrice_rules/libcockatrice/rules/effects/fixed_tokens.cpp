// Investigate and other fixed-token APIs: the support side. The resolve side is
// game/effects/fixed_tokens_handler.cpp in the network library, which runs them through the Token planner.

#include "fixed_tokens.h"

#include "../effect_registry.h"

namespace rules
{

namespace
{

const FixedTokenMaker kMakers[] = {
    {"Investigate", "c_a_clue_draw", "Num"},
};

/// Only the caster's own tokens, in a plain integer amount. Anything else the script says keeps the link manual.
QStringList checkFixedTokens(const ScriptAbility &ability, bool playerChosen)
{
    const FixedTokenMaker *maker = fixedTokenMaker(ability.api);
    const QSet<QString> allowed = {QString::fromLatin1(maker ? maker->amountParam : "Num"), "Defined"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    const QString defined = ability.param(QStringLiteral("Defined")).trimmed();
    if (!defined.isEmpty() && defined != QLatin1String("You")) {
        const QString reason = QStringLiteral("defined:%1.%2").arg(ability.api, defined);
        if (!reasons.contains(reason)) {
            reasons.append(reason);
        }
    }
    if (ability.has(QStringLiteral("ValidTgts"))) {
        reasons.append(QStringLiteral("targets:%1").arg(ability.api));
    }
    if (maker && ability.has(QString::fromLatin1(maker->amountParam))) {
        bool ok = false;
        const int amount = ability.param(QString::fromLatin1(maker->amountParam)).trimmed().toInt(&ok);
        if (!ok || amount < 1) {
            const QString reason = QStringLiteral("expr:%1.%2").arg(ability.api, QString::fromLatin1(maker->amountParam));
            if (!reasons.contains(reason)) {
                reasons.append(reason);
            }
        }
    }
    return reasons;
}

} // namespace

const FixedTokenMaker *fixedTokenMaker(const QString &api)
{
    for (const FixedTokenMaker &maker : kMakers) {
        if (api == QLatin1String(maker.api)) {
            return &maker;
        }
    }
    return nullptr;
}

void registerFixedTokensChecks(EffectRegistry &registry)
{
    for (const FixedTokenMaker &maker : kMakers) {
        EffectCheck check;
        check.check = checkFixedTokens;
        check.changesBoard = true;
        registry.add(QString::fromLatin1(maker.api), check);
    }
}

} // namespace rules
