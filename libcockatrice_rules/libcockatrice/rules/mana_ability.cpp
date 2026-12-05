#include "mana_ability.h"

#include "cost.h"

#include <QRegularExpression>

namespace rules
{
namespace
{
const QString kColors = QStringLiteral("WUBRG");
const QString kSymbols = QStringLiteral("WUBRGC");

bool allSymbols(const QStringList &tokens)
{
    if (tokens.isEmpty()) {
        return false;
    }
    for (const QString &t : tokens) {
        if (t.size() != 1 || !kSymbols.contains(t)) {
            return false;
        }
    }
    return true;
}

void parseProduced(const ScriptAbility &ability, ManaAbility &out)
{
    const QString produced = ability.param(QStringLiteral("Produced")).trimmed();
    const QStringList tokens = produced.split(QLatin1Char(' '), Qt::SkipEmptyParts);

    bool amountOk = true;
    const QString amountText = ability.param(QStringLiteral("Amount"), QStringLiteral("1")).trimmed();
    const int amount = amountText.toInt(&amountOk);
    if (!amountOk || amount < 1) {
        out.unsupported << QStringLiteral("amount:%1").arg(amountText);
        return;
    }
    out.amount = amount;

    if (tokens.isEmpty()) {
        out.unsupported << QStringLiteral("produced:none");
    } else if (tokens.first() == QLatin1String("Combo")) {
        const QStringList rest = tokens.mid(1);
        if (rest == QStringList{QStringLiteral("Any")}) {
            out.choose = true;
            out.options = kColors;
        } else if (rest == QStringList{QStringLiteral("ColorIdentity")}) {
            out.choose = true;
            out.commanderIdentity = true;
        } else if (allSymbols(rest)) {
            out.choose = true;
            out.options = rest.join(QString());
        } else {
            out.unsupported << QStringLiteral("produced:%1").arg(produced);
        }
    } else if (tokens == QStringList{QStringLiteral("Any")}) {
        out.choose = true;
        out.options = kColors;
    } else if (allSymbols(tokens)) {
        if (tokens.size() > 1 && amount != 1) {
            out.unsupported << QStringLiteral("produced:%1 x%2").arg(produced).arg(amount);
        } else {
            for (int i = 0; i < amount; ++i) {
                out.fixed += tokens.join(QString());
            }
            if (tokens.size() > 1) {
                out.amount = tokens.size();
            }
        }
    } else {
        out.unsupported << QStringLiteral("produced:%1").arg(produced);
    }
}

void addLetters(const QString &text, QString &letters)
{
    for (const QChar c : text) {
        if (kColors.contains(c) && !letters.contains(c)) {
            letters.append(c);
        }
    }
}
} // namespace

QList<ManaAbility> manaAbilities(const CardFace &face)
{
    QList<ManaAbility> result;
    static const QStringList vetoed = {QStringLiteral("SubAbility"),       QStringLiteral("ConditionPresent"),
                                       QStringLiteral("ConditionCompare"), QStringLiteral("ConditionCheckSVar"),
                                       QStringLiteral("IsPresent"),        QStringLiteral("ActivationLimit"),
                                       QStringLiteral("Activation"),       QStringLiteral("ActivationZone")};
    for (int i = 0; i < face.abilities.size(); ++i) {
        const ScriptAbility &ability = face.abilities[i];
        if (ability.kind != QLatin1String("AB") || ability.api != QLatin1String("Mana")) {
            continue;
        }
        const Cost cost = Cost::parse(ability.param(QStringLiteral("Cost")));
        if (!cost.tap || !cost.parts.isEmpty() || !cost.mana.isEmpty() || cost.untap || !cost.unknownTokens.isEmpty()) {
            continue; // only a bare `Cost$ T` is a mana ability the server runs
        }
        ManaAbility mana;
        mana.source = QStringLiteral("A:%1").arg(i);
        mana.restricted = ability.has(QStringLiteral("RestrictValid"));
        for (const QString &key : vetoed) {
            if (ability.has(key)) {
                mana.unsupported << QStringLiteral("param:%1").arg(key);
            }
        }
        parseProduced(ability, mana);
        result.append(mana);
    }

    static const QList<QPair<QString, QChar>> basics = {{QStringLiteral("Plains"), QLatin1Char('W')},
                                                        {QStringLiteral("Island"), QLatin1Char('U')},
                                                        {QStringLiteral("Swamp"), QLatin1Char('B')},
                                                        {QStringLiteral("Mountain"), QLatin1Char('R')},
                                                        {QStringLiteral("Forest"), QLatin1Char('G')}};
    const QStringList types = face.types.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (types.contains(QLatin1String("Land"))) {
        for (const auto &[name, letter] : basics) {
            if (types.contains(name)) {
                ManaAbility mana;
                mana.source = QStringLiteral("basic:%1").arg(name);
                mana.fixed = QString(letter);
                result.append(mana);
            }
        }
    }
    return result;
}

QString colorIdentity(const CardScript &script)
{
    static const QRegularExpression symbol(QStringLiteral("\\{([^}]+)\\}"));
    QString letters;
    for (const CardFace &face : script.faces) {
        addLetters(face.manaCost, letters);
        const QString colors = face.colors.toLower();
        const QList<QPair<QString, QChar>> names = {{QStringLiteral("white"), QLatin1Char('W')},
                                                    {QStringLiteral("blue"), QLatin1Char('U')},
                                                    {QStringLiteral("black"), QLatin1Char('B')},
                                                    {QStringLiteral("red"), QLatin1Char('R')},
                                                    {QStringLiteral("green"), QLatin1Char('G')}};
        for (const auto &[name, letter] : names) {
            if (colors.contains(name) && !letters.contains(letter)) {
                letters.append(letter);
            }
        }
        auto it = symbol.globalMatch(face.oracle);
        while (it.hasNext()) {
            addLetters(it.next().captured(1), letters);
        }
    }
    QString ordered;
    for (const QChar c : kColors) {
        if (letters.contains(c)) {
            ordered.append(c);
        }
    }
    return ordered;
}

} // namespace rules
