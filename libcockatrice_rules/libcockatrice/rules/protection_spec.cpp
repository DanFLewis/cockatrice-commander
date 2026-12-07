#include "protection_spec.h"

#include "gap_report.h"

namespace rules
{

ProtectionSpec ProtectionSpec::parse(const QString &keyword)
{
    ProtectionSpec spec;
    const QString text = keyword.trimmed();
    QString quality;
    if (text.startsWith(QLatin1String("Protection from "), Qt::CaseInsensitive)) {
        quality = text.mid(QStringLiteral("Protection from ").size()).trimmed();
        const QString lower = quality.toLower();
        if (lower == QLatin1String("everything")) {
            spec.present = true;
            spec.everything = true;
            spec.quality = quality;
            return spec;
        }
        if (lower == QLatin1String("each color")) {
            spec.present = true;
            spec.eachColor = true;
            spec.quality = quality;
            return spec;
        }
        static const QStringList colors = {QStringLiteral("white"), QStringLiteral("blue"), QStringLiteral("black"),
                                           QStringLiteral("red"), QStringLiteral("green")};
        if (!colors.contains(lower)) {
            return spec; // "Protection from black and from red" and the like: left to the players
        }
        spec.selector = ValidSelector::parse(QStringLiteral("Card.%1").arg(lower.at(0).toUpper() + lower.mid(1)));
    } else if (text.startsWith(QLatin1String("Protection:"))) {
        quality = text.section(QLatin1Char(':'), 1, 1).trimmed();
        if (quality.isEmpty()) {
            return spec;
        }
        spec.selector = ValidSelector::parse(quality);
    } else {
        return spec;
    }
    spec.present = true;
    spec.quality = quality;
    return spec;
}

Match ProtectionSpec::matches(const CardFacts &source) const
{
    if (!present) {
        return Match::No;
    }
    if (unreadable) {
        reportGap(QStringLiteral("protection:unknown"), quality);
        return Match::Unknown;
    }
    if (everything) {
        return Match::Yes;
    }
    if (eachColor) {
        if (!source.colorsKnown) {
            reportGap(QStringLiteral("protection:unknown"), quality);
            return Match::Unknown;
        }
        return source.colors.isEmpty() ? Match::No : Match::Yes;
    }
    if (!selector.isSupported()) {
        reportGap(QStringLiteral("protection:unknown"), quality);
        return Match::Unknown;
    }
    return selector.matches(source);
}

QList<ProtectionSpec> ProtectionSpec::allIn(const QStringList &keywords)
{
    QList<ProtectionSpec> out;
    for (const QString &keyword : keywords) {
        if (!keyword.startsWith(QLatin1String("Protection"))) {
            continue;
        }
        ProtectionSpec spec = parse(keyword);
        if (!spec.present) {
            spec.present = true;
            spec.unreadable = true;
            spec.quality = keyword.trimmed();
        }
        out.append(spec);
    }
    return out;
}

bool ProtectionSpec::anyIn(const QStringList &keywords)
{
    return !allIn(keywords).isEmpty();
}

} // namespace rules
