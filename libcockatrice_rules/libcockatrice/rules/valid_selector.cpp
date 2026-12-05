#include "valid_selector.h"

#include <QRegularExpression>
#include <QSet>

namespace rules
{

namespace
{

bool isTypeWord(const QString &word)
{
    // Card types, supertypes and subtypes are single capitalised words. Words that name players,
    // spells or other non-card things are not types.
    static const QRegularExpression shape(QStringLiteral("^[A-Z][A-Za-z]*$"));
    static const QSet<QString> notTypes = {"Player", "Opponent", "You", "Any",   "Spell", "Ability",
                                           "Emblem", "Targeted", "Defined", "Triggered", "Remembered"};
    return shape.match(word).hasMatch() && !notTypes.contains(word);
}

/// Three-valued AND.
Match both(Match a, Match b)
{
    if (a == Match::No || b == Match::No) {
        return Match::No;
    }
    return (a == Match::Unknown || b == Match::Unknown) ? Match::Unknown : Match::Yes;
}

Match hasType(const CardFacts &card, const QString &word)
{
    if (card.types.contains(word)) {
        return Match::Yes;
    }
    return card.typesKnown ? Match::No : Match::Unknown;
}

/// Type words that may follow a dot as a property (`Land.Snow`, `Creature.Legendary`). Colours and
/// anything the server doesn't know (Token, Historic, Colorless, subtypes) stay unsupported.
const QSet<QString> &typeProps()
{
    static const QSet<QString> words = {"Basic",   "Legendary", "Snow",     "World",  "Artifact", "Creature",
                                        "Enchantment", "Instant", "Land",   "Planeswalker", "Sorcery", "Battle",
                                        "Plains",  "Island",    "Swamp",    "Mountain", "Forest"};
    return words;
}

Match notType(Match m)
{
    return m == Match::Yes ? Match::No : m == Match::No ? Match::Yes : Match::Unknown;
}

} // namespace

ValidSelector ValidSelector::parse(const QString &text)
{
    static const QSet<QString> props = {"YouCtrl", "OppCtrl", "YouDontCtrl", "Other",
                                        "Self",    "tapped",  "untapped", "EquippedBy",
                                        "EnchantedBy", "AttachedBy", "YouOwn", "OppOwn"};
    ValidSelector selector;
    for (const QString &alternative : text.trimmed().split(QLatin1Char(','))) {
        const QString part = alternative.trimmed();
        Term term;
        const int dot = part.indexOf(QLatin1Char('.'));
        term.base = dot < 0 ? part : part.left(dot);
        if (dot >= 0) {
            term.props = part.mid(dot + 1).split(QLatin1Char('+'));
        }
        if (!isTypeWord(term.base)) {
            selector.unsupported.append(term.base.isEmpty() ? QStringLiteral("(empty)") : term.base);
        }
        for (const QString &prop : term.props) {
            const bool negatedType = prop.startsWith(QLatin1String("non")) && isTypeWord(prop.mid(3));
            if (!props.contains(prop) && !negatedType && !typeProps().contains(prop)) {
                selector.unsupported.append(prop);
            }
        }
        selector.alternatives.append(term);
    }
    return selector;
}

Match ValidSelector::matchTerm(const Term &term, const CardFacts &card)
{
    // On the battlefield every card is a permanent, so Card and Permanent match anything.
    Match result = (term.base == QLatin1String("Card") || term.base == QLatin1String("Permanent"))
                       ? Match::Yes
                       : hasType(card, term.base);
    for (const QString &prop : term.props) {
        Match m = Match::Yes;
        if (prop == QLatin1String("YouCtrl")) {
            m = card.youControl ? Match::Yes : Match::No;
        } else if (prop == QLatin1String("OppCtrl") || prop == QLatin1String("YouDontCtrl")) {
            m = card.youControl ? Match::No : Match::Yes;
        } else if (prop == QLatin1String("YouOwn")) {
            m = !card.ownerKnown ? Match::Unknown : card.youOwn ? Match::Yes : Match::No;
        } else if (prop == QLatin1String("OppOwn")) {
            m = !card.ownerKnown ? Match::Unknown : card.youOwn ? Match::No : Match::Yes;
        } else if (prop == QLatin1String("Other")) {
            m = card.isSource ? Match::No : Match::Yes;
        } else if (prop == QLatin1String("Self")) {
            m = card.isSource ? Match::Yes : Match::No;
        } else if (prop == QLatin1String("EquippedBy") || prop == QLatin1String("EnchantedBy") ||
                   prop == QLatin1String("AttachedBy")) {
            m = card.sourceAttachedTo ? Match::Yes : Match::No;
        } else if (prop == QLatin1String("tapped")) {
            m = card.tapped ? Match::Yes : Match::No;
        } else if (prop == QLatin1String("untapped")) {
            m = card.tapped ? Match::No : Match::Yes;
        } else if (typeProps().contains(prop)) {
            m = hasType(card, prop);
        } else if (prop.startsWith(QLatin1String("non"))) {
            m = notType(hasType(card, prop.mid(3)));
        } else {
            m = Match::Unknown; // a property the server does not know can't be answered
        }
        result = both(result, m);
    }
    return result;
}

Match ValidSelector::matches(const CardFacts &card) const
{
    Match result = Match::No;
    for (const Term &term : alternatives) {
        const Match m = matchTerm(term, card);
        if (m == Match::Yes) {
            return Match::Yes;
        }
        if (m == Match::Unknown) {
            result = Match::Unknown;
        }
    }
    return result;
}

} // namespace rules
