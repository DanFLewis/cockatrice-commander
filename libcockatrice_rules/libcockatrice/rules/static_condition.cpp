#include "static_condition.h"
#include "gap_report.h"

#include <QSet>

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
    static const QStringList keys = {"IsPresent2",         "PresentCompare2", "PresentZone2",
                                     "PresentPlayer",   "PresentDefined",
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

/// The named Forge conditions, from the controller's side of the board. Unset when a needed fact is unknown.
std::optional<bool> measureNamed(const QString &name, const BoardView &board)
{
    if (name == QLatin1String("PlayerTurn") || name == QLatin1String("NotPlayerTurn")) {
        if (!board.yourTurn) {
            return std::nullopt;
        }
        return name == QLatin1String("PlayerTurn") ? *board.yourTurn : !*board.yourTurn;
    }
    if (name == QLatin1String("Threshold")) {
        return board.yourGraveyard.size() >= 7;
    }
    if (name == QLatin1String("Hellbent")) {
        return board.yourHandSize == 0;
    }
    if (name == QLatin1String("Metalcraft")) {
        const ValidSelector artifacts = ValidSelector::parse(QStringLiteral("Artifact.YouCtrl"));
        int total = 0;
        bool known = true;
        for (const CardFacts &card : board.battlefield) {
            const Match m = artifacts.matches(card);
            known = known && m != Match::Unknown;
            total += m == Match::Yes ? 1 : 0;
        }
        if (total >= 3) {
            return true; // enough already, whatever the unknown ones are
        }
        return known ? std::optional<bool>(false) : std::nullopt;
    }
    if (name == QLatin1String("Delirium")) {
        static const QStringList cardTypes = {"Artifact", "Battle",  "Creature", "Enchantment", "Instant",
                                              "Kindred",  "Land",    "Planeswalker", "Sorcery"};
        QSet<QString> seen;
        for (const CardFacts &card : board.yourGraveyard) {
            if (!card.typesKnown) {
                return std::nullopt; // an unknown card might be a new type
            }
            for (const QString &type : card.types) {
                if (cardTypes.contains(type)) {
                    seen.insert(type);
                }
            }
        }
        return seen.size() >= 4;
    }
    return std::nullopt;
}

} // namespace

bool ConditionCompare::parse(const QString &text, ConditionCompare &out)
{
    return parseCompare(text, out);
}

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
    StaticCondition result = parseParams(ability);
    // SET-PT-STATION: `Station$ N` (CR 702.184c) holds while the source has N or more charge counters, the same gate as
    // `IsPresent$ Card.Self+counters_GEN_CHARGE`. Only Continuous statics carry it, so parseParams doesn't read it.
    if (ability.has(QStringLiteral("Station"))) {
        result.conditional = true;
        bool ok = false;
        const int threshold = ability.param(QStringLiteral("Station")).trimmed().toInt(&ok);
        if (!ok || threshold < 1 || result.hasPresence) {
            result.reasons.append(QStringLiteral("param:Station"));
        } else {
            result.hasPresence = true;
            result.presentSelector =
                ValidSelector::parse(QStringLiteral("Card.Self+counters_GE%1_CHARGE").arg(threshold));
            result.presentCompare = ConditionCompare{}; // GE1: the source itself is there
            result.presentZone = QStringLiteral("Battlefield");
            for (const QString &part : result.presentSelector.unsupported) {
                result.reasons.append(QStringLiteral("selector:") + part);
            }
        }
    }
    return result;
}

StaticCondition StaticCondition::parseParams(const ScriptAbility &ability)
{
    StaticCondition result;
    if (!ability.isValid()) {
        return result;
    }

    if (ability.has(QStringLiteral("Condition"))) {
        const QString name = ability.param(QStringLiteral("Condition")).trimmed();
        static const QStringList known = {"PlayerTurn", "NotPlayerTurn", "Threshold",
                                          "Hellbent",   "Metalcraft",     "Delirium"};
        result.conditional = true;
        if (known.contains(name)) {
            result.named = name;
        } else {
            result.reasons.append(QStringLiteral("param:Condition"));
            result.reasons.append(QStringLiteral("condition:") + name);
        }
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

    // CheckSecondSVar$ / SecondSVarCompare$: a second count expression, ANDed with the first.
    if (ability.has(QStringLiteral("CheckSecondSVar"))) {
        result.conditional = true;
        result.hasSecondSVarCheck = true;
        result.secondSvarName = ability.param(QStringLiteral("CheckSecondSVar")).trimmed();
        if (result.secondSvarName.isEmpty()) {
            result.reasons.append(QStringLiteral("param:CheckSecondSVar"));
        }
        if (ability.has(QStringLiteral("SecondSVarCompare"))) {
            const QString text = ability.param(QStringLiteral("SecondSVarCompare"));
            if (!parseCompare(text, result.secondSvarCompare)) {
                result.reasons.append(QStringLiteral("compare:") + text.trimmed());
            }
        }
    } else if (ability.has(QStringLiteral("SecondSVarCompare"))) {
        result.conditional = true;
        result.reasons.append(QStringLiteral("param:SecondSVarCompare"));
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
    if (hasSecondSVarCheck && !secondSvarName.isEmpty()) {
        check(secondSvarName);
        if (!secondSvarCompare.operandSVar.isEmpty()) {
            check(secondSvarCompare.operandSVar);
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
    if (!named.isEmpty()) {
        counts.named = measureNamed(named, board);
    }
    if (hasSVarCheck) {
        counts.svar = evalSVar(svarName, board, svars);
        if (!svarCompare.operandSVar.isEmpty()) {
            counts.svarOperand = evalSVar(svarCompare.operandSVar, board, svars);
        }
    }
    if (hasSecondSVarCheck) {
        counts.secondSvar = evalSVar(secondSvarName, board, svars);
        if (!secondSvarCompare.operandSVar.isEmpty()) {
            counts.secondSvarOperand = evalSVar(secondSvarCompare.operandSVar, board, svars);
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
        { reportGap(QStringLiteral("static:unknown"), QString()); return Match::Unknown; } // GAP-LOG-2
    }
    Match result = Match::Yes;
    if (!named.isEmpty()) {
        if (!counts.named) {
            { reportGap(QStringLiteral("static:unknown"), QString()); return Match::Unknown; } // GAP-LOG-2
        }
        if (!*counts.named) {
            return Match::No;
        }
    }
    if (hasSVarCheck) {
        Match m;
        if (!holds(svarCompare, counts.svar, counts.svarOperand, m)) {
            { reportGap(QStringLiteral("static:unknown"), QString()); return Match::Unknown; } // GAP-LOG-2
        }
        if (m == Match::No) {
            return Match::No;
        }
    }
    if (hasSecondSVarCheck) {
        Match m;
        if (!holds(secondSvarCompare, counts.secondSvar, counts.secondSvarOperand, m)) {
            { reportGap(QStringLiteral("static:unknown"), QString()); return Match::Unknown; } // GAP-LOG-2
        }
        if (m == Match::No) {
            return Match::No;
        }
    }
    if (hasPresence) {
        Match m;
        if (!holds(presentCompare, counts.present, counts.presentOperand, m)) {
            { reportGap(QStringLiteral("static:unknown"), QString()); return Match::Unknown; } // GAP-LOG-2
        }
        if (m == Match::No) {
            return Match::No;
        }
    }
    return result;
}

} // namespace rules
