#ifndef RULES_ETB_COUNTER_H
#define RULES_ETB_COUNTER_H

#include <QString>
#include <QStringList>

namespace rules
{

/**
 * A card's own `K:etbCounter:TYPE:COUNT[:CONDITION:DESCRIPTION]` keyword: it enters the battlefield with COUNT
 * counters of TYPE. Only the unconditional form with a fixed count of one counter kind is understood; anything
 * else (a CheckSVar$ condition, X or other expressions, `EACH` lists) is listed in `unsupported` as a
 * `keyword:etbCounter.*` reason and the keyword stays manual.
 */
struct EtbCounter
{
    QString type;  ///< Forge's name (`P1P1`, `OIL`); Server_Card::normalizeCounterType maps it
    int count = 0; ///< how many counters
    QStringList unsupported;

    bool isValid() const
    {
        return unsupported.isEmpty() && count > 0 && !type.isEmpty();
    }

    /// Parses one `K:` value (everything after "K:"). Returns an invalid result for other keywords, with no
    /// `unsupported` reasons.
    static EtbCounter parse(const QString &keyword);
};

} // namespace rules

#endif
