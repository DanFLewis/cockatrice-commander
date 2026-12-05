#include "target_spec.h"

namespace rules
{

TargetSpec TargetSpec::parse(const QString &text, bool allowX)
{
    TargetSpec spec;
    QStringList cardParts;
    for (const QString &alternative : text.trimmed().split(QLatin1Char(','))) {
        const QString part = alternative.trimmed();
        if (part == QLatin1String("Player")) {
            spec.players = Any;
        } else if (part == QLatin1String("Opponent") || part == QLatin1String("Player.Opponent")) {
            if (spec.players == None) {
                spec.players = OpponentsOnly;
            }
        } else if (part == QLatin1String("Any")) {
            spec.players = Any;
            spec.cardTerms.append(part);
            cardParts << QStringLiteral("Creature") << QStringLiteral("Planeswalker") << QStringLiteral("Battle");
        } else if (part.startsWith(QLatin1String("Player.")) || part.startsWith(QLatin1String("Opponent."))) {
            spec.unsupported.append(part);
        } else {
            spec.cardTerms.append(part);
            cardParts.append(part);
        }
    }
    if (!cardParts.isEmpty()) {
        spec.hasCards = true;
        spec.cards = ValidSelector::parse(cardParts.join(QLatin1Char(',')), allowX);
        spec.unsupported.append(spec.cards.unsupported);
    }
    return spec;
}

} // namespace rules
