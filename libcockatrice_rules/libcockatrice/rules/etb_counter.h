#ifndef RULES_ETB_COUNTER_H
#define RULES_ETB_COUNTER_H

#include <QMap>
#include <QString>
#include <QStringList>

namespace rules
{

/**
 * A card's own `K:etbCounter:TYPE:COUNT[:CONDITION:DESCRIPTION]` keyword: it enters the battlefield with COUNT
 * counters of TYPE (a replacement effect, applied by the server as the card enters). COUNT is an integer or an
 * amount the face's SVars name (`X` with `SVar:X:Count$...`, anything CountExpr::parseAmount reads). CONDITION is
 * empty / `no Condition`, or `CheckSVar$ <SVar>` with an optional `| SVarCompare$ <GE|GT|LE|LT|EQ|NE><n>` (the
 * SVar is a CountExpr; the default test is "at least 1"). Anything else (other condition kinds, `EACH` lists, an
 * amount or SVar CountExpr can't read) is listed in `unsupported` as a `keyword:etbCounter.*` reason and the
 * keyword stays manual.
 */
struct EtbCounter
{
    QString type;      ///< Forge's name (`P1P1`, `OIL`); Server_Card::normalizeCounterType maps it
    int count = 0;     ///< how many counters, when the count is a plain integer
    QString countExpr; ///< the amount text (`X`, `Count$...`) when the count is not a plain integer
    QString checkSvar; ///< the SVar a `CheckSVar$` condition reads; empty for an unconditional keyword
    QString compareOp = QStringLiteral("GE"); ///< EQ NE GE GT LE LT
    int compareValue = 1;
    QStringList unsupported;

    bool isValid() const
    {
        return unsupported.isEmpty() && !type.isEmpty() && (count > 0 || !countExpr.isEmpty());
    }

    /// Whether @p value passes the condition's SVarCompare test.
    bool compareHolds(int value) const;

    /// Parses one `K:` value (everything after "K:"). @p svars are the face's SVars, for an amount or condition
    /// that names one. Returns an invalid result for other keywords, with no `unsupported` reasons.
    static EtbCounter parse(const QString &keyword, const QMap<QString, QString> &svars = {});
};

} // namespace rules

#endif
