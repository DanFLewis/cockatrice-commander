#include "static_condition.h"

namespace rules
{

namespace
{

bool parseCompare(const QString &text, ConditionCompare &out)
{
    const QString t = text.trimmed();
    if (t.size() < 3) {
        return false;
    }
    const QString op = t.left(2);
    if (op == QLatin1String("GE")) {
        out.op = ConditionCompare::GE;
    } else if (op == QLatin1String("GT")) {
        out.op = ConditionCompare::GT;
    } else if (op == QLatin1String("LE")) {
        out.op = ConditionCompare::LE;
    } else if (op == QLatin1String("LT")) {
        out.op = ConditionCompare::LT;
    } else if (op == QLatin1String("EQ")) {
        out.op = ConditionCompare::EQ;
    } else if (op == QLatin1String("NE")) {
        out.op = ConditionCompare::NE;
    } else {
        return false;
    }
    const QString rest = t.mid(2);
    bool ok = false;
    const int n = rest.toInt(&ok);
    if (ok) {
        out.value = n;
        out.operandSVar.clear();
        return true;
    }
    // An SVar name operand: a letter first, then letters, digits or underscores.
    if (!rest.at(0).isLetter()) {
        return false;
    }
    for (const QChar c : rest) {
        if (!c.isLetterOrNumber() && c != QLatin1Char('_')) {
            return false;
        }
    }
    out.operandSVar = rest;
    return true;
}

// Parameters that gate a static in ways this type doesn't express.
bool isOtherConditionKey(const QString &key)
{
    static const QStringList keys = {"Condition",       "IsPresent2",         "PresentCompare2", "PresentZone2",
                                     "PresentPlayer",   "PresentDefined",     "CheckSecondSVar", "SecondSVarCompare",
                                     "CheckThirdSVar",  "ThirdSVarCompare",   "IsPresent3",      "PresentCompare3",
                                     "PresentZone3",    "ConditionDefined",   "ConditionPresent", "ConditionCompare",
                                     "ConditionZone",   "ConditionCheckSVar", "ConditionSVarCompare"};
    return keys.contains(key);
}

bool holds(const ConditionCompare &cmp, const std::optional<int> &left, const std::optional<int> &operand,
           Match &result)
{
    if (!left) {
        result = Match::Unknown;
        return false;
    }
    int right = cmp.value;
    if (!cmp.operandSVar.isEmpty()) {
        if (!operand) {
            result = Match::Unknown;
            return false;
        }
        right = *operand;
    }
    result = cmp.test(*left, right) ? Match::Yes : Match::No;
    return true;
}

std::optional<int> evalSVar(const QString &name, const BoardView &board, const QMap<QString, QString> &svars)
{
    return CountExpr::parseAmount(name, svars).evaluate(board);
}

} // namespace

bool ConditionCompare::test(int left, int right) const
{
    switch (op) {
        case GE:
            return left >= right;
        case GT:
            return left > right;
        case LE:
            return left <= right;
        case LT:
            return left < right;
        case EQ:
            return left == right;
        case NE:
            return left != right;
    }
    return false;
}

StaticCondition StaticCondition::parse(const ScriptAbility &ability)
{
    if (!ability.isValid() || ability.kind != QLatin1String("Mode") || ability.api != QLatin1String("Continuous")) {
        return {};
    }
    return parseParams(ability);
}

StaticCondition StaticCondition::parseParams(const ScriptAbility &ability)
{
    StaticCondition result;
    if (!ability.isValid()) {
        return result;
    }

    for (const auto &param : ability.params) {
        const QString &key = param.first;
        if (isOtherConditionKey(key)) {
            result.conditional = true;
            result.reasons.append(QStringLiteral("param:") + key);
        }
    }

    if (ability.has(QStringLiteral("CheckSVar"))) {
        result.conditional = true;
        result.hasSVarCheck = true;
        result.svarName = ability.param(QStringLiteral("CheckSVar")).trimmed();
        if (result.svarName.isEmpty()) {
            result.reasons.append(QStringLiteral("param:CheckSVar"));
        }
        if (ability.has(QStringLiteral("SVarCompare"))) {
            const QString text = ability.param(QStringLiteral("SVarCompare"));
            if (!parseCompare(text, result.svarCompare)) {
                result.reasons.append(QStringLiteral("compare:") + text.trimmed());
            }
        }
    } else if (ability.has(QStringLiteral("SVarCompare"))) {
        result.conditional = true;
        result.reasons.append(QStringLiteral("param:SVarCompare"));
    }

    if (ability.has(QStringLiteral("IsPresent"))) {
        result.conditional = true;
        result.hasPresence = true;
        result.presentSelector = ValidSelector::parse(ability.param(QStringLiteral("IsPresent")).trimmed());
        for (const QString &part : result.presentSelector.unsupported) {
            result.reasons.append(QStringLiteral("selector:") + part);
        }
        if (ability.has(QStringLiteral("PresentCompare"))) {
            const QString text = ability.param(QStringLiteral("PresentCompare"));
            if (!parseCompare(text, result.presentCompare)) {
                result.reasons.append(QStringLiteral("compare:") + text.trimmed());
            }
        }
        if (ability.has(QStringLiteral("PresentZone"))) {
            const QString zone = ability.param(QStringLiteral("PresentZone")).trimmed();
            if (zone == QLatin1String("Battlefield") || zone == QLatin1String("Graveyard")) {
                result.presentZone = zone;
            } else {
                result.reasons.append(QStringLiteral("zone:") + zone);
            }
        }
    } else {
        for (const QString &key : {QStringLiteral("PresentCompare"), QStringLiteral("PresentZone")}) {
            if (ability.has(key)) {
                result.conditional = true;
                result.reasons.append(QStringLiteral("param:") + key);
            }
        }
    }
    return result;
}

QStringList StaticCondition::unmeasurable(const QMap<QString, QString> &svars) const
{
    QStringList missing;
    const auto check = [&](const QString &name) {
        const CountExpr expr = CountExpr::parseAmount(name, svars);
        if (!expr.isSupported()) {
            missing.append(expr.unsupported.isEmpty() ? QStringList{QStringLiteral("count:?")} : expr.unsupported);
        }
    };
    if (hasSVarCheck && !svarName.isEmpty()) {
        check(svarName);
        if (!svarCompare.operandSVar.isEmpty()) {
            check(svarCompare.operandSVar);
        }
    }
    if (hasPresence && !presentCompare.operandSVar.isEmpty()) {
        check(presentCompare.operandSVar);
    }
    return missing;
}

StaticConditionCounts StaticCondition::measure(const BoardView &board, const QMap<QString, QString> &svars) const
{
    StaticConditionCounts counts;
    if (hasSVarCheck) {
        counts.svar = evalSVar(svarName, board, svars);
        if (!svarCompare.operandSVar.isEmpty()) {
            counts.svarOperand = evalSVar(svarCompare.operandSVar, board, svars);
        }
    }
    if (hasPresence) {
        int total = 0;
        bool known = true;
        const auto scan = [&](const QList<CardFacts> &cards) {
            for (const CardFacts &card : cards) {
                const Match m = presentSelector.matches(card);
                if (m == Match::Unknown) {
                    known = false;
                } else if (m == Match::Yes) {
                    ++total;
                }
            }
        };
        if (presentZone == QLatin1String("Graveyard")) {
            scan(board.yourGraveyard);
            scan(board.oppGraveyards);
        } else {
            scan(board.battlefield);
        }
        if (known) {
            counts.present = total;
        }
        if (!presentCompare.operandSVar.isEmpty()) {
            counts.presentOperand = evalSVar(presentCompare.operandSVar, board, svars);
        }
    }
    return counts;
}

Match StaticCondition::evaluate(const StaticConditionCounts &counts) const
{
    if (!isSupported()) {
        return Match::Unknown;
    }
    Match result = Match::Yes;
    if (hasSVarCheck) {
        Match m;
        if (!holds(svarCompare, counts.svar, counts.svarOperand, m)) {
            return Match::Unknown;
        }
        if (m == Match::No) {
            return Match::No;
        }
    }
    if (hasPresence) {
        Match m;
        if (!holds(presentCompare, counts.present, counts.presentOperand, m)) {
            return Match::Unknown;
        }
        if (m == Match::No) {
            return Match::No;
        }
    }
    return result;
}

} // namespace rules
