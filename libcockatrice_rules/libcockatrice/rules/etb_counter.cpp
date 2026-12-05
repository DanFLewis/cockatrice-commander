#include "etb_counter.h"

namespace rules
{

EtbCounter EtbCounter::parse(const QString &keyword)
{
    EtbCounter result;
    const QStringList parts = keyword.split(QLatin1Char(':'));
    if (parts.value(0).trimmed() != QLatin1String("etbCounter")) {
        return result;
    }
    const QString type = parts.value(1).trimmed();
    if (type.isEmpty() || type.startsWith(QLatin1String("EACH")) || type.contains(QLatin1Char(','))) {
        result.unsupported.append(QStringLiteral("keyword:etbCounter.type"));
        return result;
    }
    bool ok = false;
    const int count = parts.value(2).trimmed().toInt(&ok);
    if (!ok || count <= 0) {
        result.unsupported.append(QStringLiteral("keyword:etbCounter.count"));
        return result;
    }
    // Anything after the count is `CONDITION:DESCRIPTION`; only "no Condition" means always.
    const QString condition = parts.value(3).trimmed();
    if (!condition.isEmpty() && condition != QLatin1String("no Condition")) {
        result.unsupported.append(QStringLiteral("keyword:etbCounter.condition"));
        return result;
    }
    result.type = type;
    result.count = count;
    return result;
}

} // namespace rules
