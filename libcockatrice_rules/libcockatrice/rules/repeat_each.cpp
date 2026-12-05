// RepeatEach over players: the support side and the chain rewrite. The resolver (game/server_card_effects.cpp)
// calls RepeatEachPlan::instantiate() once per player while it expands a spell's chain.

#include "repeat_each.h"

#include "effect_registry.h"
#include "flow_spec.h"
#include "script_support.h"

#include <QRegularExpression>
#include <QSet>

namespace rules
{

bool isRememberedPlayer(const QString &defined)
{
    const QString who = defined.trimmed();
    return who == QLatin1String(kRememberedPlayer) ||
           who.startsWith(QLatin1String(kRememberedPlayer) + QLatin1Char(':'));
}

int rememberedPlayerId(const QString &defined)
{
    const QString who = defined.trimmed();
    const qsizetype colon = who.indexOf(QLatin1Char(':'));
    if (colon < 0 || !isRememberedPlayer(who)) {
        return -1;
    }
    bool ok = false;
    const int id = who.mid(colon + 1).toInt(&ok);
    return ok ? id : -1;
}

int RepeatEachPlan::rounded(int value, const QString &round)
{
    if (round == QLatin1String("HalfUp")) {
        return (value + 1) / 2;
    }
    if (round == QLatin1String("HalfDown")) {
        return value / 2;
    }
    return value;
}

namespace
{

bool isRememberedForm(const QString &value)
{
    const QString v = value.trimmed();
    return v == QLatin1String("Player.IsRemembered") || v == QLatin1String("Remembered");
}

bool parseAmount(const QString &text, RepeatEachPlan::Amount &out)
{
    static const QRegularExpression shape(
        QStringLiteral("^PlayerCountRemembered\\$(LifeTotal|CardsInHand|CardsInLibrary|CardsInGraveyard)(?:/(HalfUp|HalfDown))?$"));
    const QRegularExpressionMatch m = shape.match(text.trimmed());
    if (!m.hasMatch()) {
        return false;
    }
    out.stat = m.captured(1);
    out.round = m.captured(2);
    return true;
}

} // namespace

RepeatEachPlan RepeatEachPlan::parse(const ScriptAbility &link, const QMap<QString, QString> &svars)
{
    RepeatEachPlan plan;
    QStringList &r = plan.reasons;
    if (!link.isValid() || link.api != QLatin1String("RepeatEach")) {
        r << QStringLiteral("api:RepeatEach");
        return plan;
    }
    static const QSet<QString> allowed = {"RepeatPlayers", "RepeatSubAbility", "SubAbility", "DamageMap",
                                          "ChangeZoneTable", "Cost"};
    for (const auto &[key, value] : link.params) {
        if (key.endsWith(QLatin1String("Description")) || key.startsWith(QLatin1String("AI"))) {
            continue;
        }
        if (key == QLatin1String("RepeatCards") || key == QLatin1String("DefinedCards")) {
            r << QStringLiteral("param:RepeatEach.%1").arg(key);
        } else if (!allowed.contains(key)) {
            r << QStringLiteral("param:RepeatEach.%1").arg(key);
        }
    }
    const QString players = link.param(QStringLiteral("RepeatPlayers")).trimmed();
    if (players == QLatin1String("Player")) {
        plan.who = Who::Players;
    } else if (players == QLatin1String("Opponent") || players == QLatin1String("Player.Opponent")) {
        plan.who = Who::Opponents;
    } else {
        r << QStringLiteral("param:RepeatEach.RepeatPlayers:%1").arg(players.isEmpty() ? QStringLiteral("missing") : players);
    }
    QString name = link.param(QStringLiteral("RepeatSubAbility")).trimmed();
    if (name.isEmpty()) {
        r << QStringLiteral("param:RepeatEach.RepeatSubAbility:missing");
        return plan;
    }
    QSet<QString> seen;
    while (!name.isEmpty()) {
        if (seen.contains(name) || plan.chain.size() >= 8) {
            r << QStringLiteral("chain:too-deep");
            break;
        }
        seen.insert(name);
        if (!svars.contains(name)) {
            r << QStringLiteral("svar-missing:") + name;
            break;
        }
        ScriptAbility sub = ScriptAbility::parse(svars.value(name));
        if (!sub.isValid()) {
            r << QStringLiteral("unparsed");
            break;
        }
        if (sub.api == QLatin1String("RepeatEach")) {
            r << QStringLiteral("param:RepeatEach.nested");
            break;
        }
        const int linkIndex = plan.chain.size();
        name = sub.param(QStringLiteral("SubAbility")).trimmed();
        QList<QPair<QString, QString>> params;
        for (auto [key, value] : sub.params) {
            if (key == QLatin1String("SubAbility")) {
                continue; // the chain is flattened here
            }
            if (key == QLatin1String("Defined") && isRememberedForm(value)) {
                value = QString::fromLatin1(kRememberedPlayer);
            } else if (sub.api == QLatin1String("Token") && key == QLatin1String("TokenAttacking") &&
                       (value.trimmed() == QLatin1String("Remembered") ||
                        value.trimmed().startsWith(QLatin1String("RememberedPlayer")))) {
                // Tokens that enter attacking the player this iteration is on (and, when written so, their planeswalkers).
                value = QString::fromLatin1(kRememberedPlayer) +
                        (value.contains(QLatin1String("Planeswalker")) ? QStringLiteral("&PW") : QString());
            } else if (key.startsWith(QLatin1String("Remember")) || key.startsWith(QLatin1String("Forget"))) {
                if (value.trimmed() != QLatin1String("False")) {
                    r << QStringLiteral("repeat:%1.%2").arg(sub.api, key);
                }
            } else if (value.contains(QLatin1String("Remembered"))) {
                r << QStringLiteral("repeat:%1.%2").arg(sub.api, key);
            } else if (svars.contains(value.trimmed()) && svars.value(value.trimmed()).contains(QLatin1String("Remembered"))) {
                Amount amount;
                if (!parseAmount(svars.value(value.trimmed()), amount)) {
                    r << QStringLiteral("repeat:%1.%2.expr").arg(sub.api, key);
                } else if (linkIndex != 0) {
                    r << QStringLiteral("repeat:%1.%2.after-effect").arg(sub.api, key);
                } else {
                    amount.link = linkIndex;
                    amount.key = key;
                    plan.amounts.append(amount);
                }
            }
            params.append({key, value});
        }
        sub.params = params;
        plan.chain.append(sub);
    }
    r.removeDuplicates();
    return plan;
}

QList<ScriptAbility> RepeatEachPlan::instantiate(int playerId, const std::function<int(const QString &)> &stat) const
{
    QList<ScriptAbility> out = chain;
    if (playerId >= 0) {
        for (ScriptAbility &sub : out) {
            for (auto &pair : sub.params) {
                if (pair.first == QLatin1String("Defined") && pair.second == QLatin1String(kRememberedPlayer)) {
                    pair.second = QStringLiteral("%1:%2").arg(QLatin1String(kRememberedPlayer)).arg(playerId);
                } else if (pair.first == QLatin1String("TokenAttacking") &&
                           pair.second.startsWith(QLatin1String(kRememberedPlayer)) && !pair.second.contains(QLatin1Char(':'))) {
                    // "RepeatEachPlayer" or "RepeatEachPlayer&PW" -> "RepeatEachPlayer:<id>[&PW]"
                    pair.second.insert(QByteArray(kRememberedPlayer).size(), QStringLiteral(":%1").arg(playerId));
                }
            }
        }
    }
    for (const Amount &amount : amounts) {
        ScriptAbility &sub = out[amount.link];
        for (auto &pair : sub.params) {
            if (pair.first == amount.key) {
                pair.second = QString::number(rounded(playerId >= 0 ? stat(amount.stat) : 1, amount.round));
            }
        }
    }
    return out;
}

namespace
{

QStringList checkRepeatEach(const ScriptAbility &ability, bool playerChosen, const QMap<QString, QString> *svars)
{
    if (!svars) {
        return {QStringLiteral("param:RepeatEach.svars")};
    }
    const RepeatEachPlan plan = RepeatEachPlan::parse(ability, *svars);
    QStringList reasons = plan.reasons;
    if (!reasons.isEmpty()) {
        reasons.removeDuplicates();
        return reasons;
    }
    const QList<ScriptAbility> chain = plan.instantiate(-1, [](const QString &) { return 1; });
    bool targeted = false;
    for (const ScriptAbility &sub : chain) {
        if (sub.has(QStringLiteral("ValidTgts"))) {
            reasons << QStringLiteral("repeat:%1.ValidTgts").arg(sub.api); // one arrow set per link, not per player
            continue;
        }
        reasons.append(checkAbilityLink(sub, playerChosen, svars, {}, targeted));
    }
    reasons.removeDuplicates();
    return reasons;
}

} // namespace

void registerRepeatEachChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = [](const ScriptAbility &ability, bool playerChosen) {
        Q_UNUSED(ability)
        Q_UNUSED(playerChosen)
        return QStringList{QStringLiteral("param:RepeatEach.svars")};
    };
    check.checkWithSvars = checkRepeatEach;
    registry.add(QStringLiteral("RepeatEach"), check);
}

} // namespace rules
