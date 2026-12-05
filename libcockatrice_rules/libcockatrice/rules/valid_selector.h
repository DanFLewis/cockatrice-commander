#ifndef COCKATRICE_RULES_VALID_SELECTOR_H
#define COCKATRICE_RULES_VALID_SELECTOR_H

#include <QList>
#include <QString>
#include <QStringList>

namespace rules
{

/**
 * What a selector needs to know about one card. The server fills it from Server_Card and the
 * card's script; typesKnown is false when the card has no script (most tokens).
 */
struct CardFacts
{
    bool typesKnown = false;
    QStringList types; ///< every word of the type line: "Legendary", "Creature", "Elf", ...
    bool tapped = false;
    bool youControl = false; ///< controlled by the player resolving the effect
    bool ownerKnown = false; ///< youOwn is meaningful (graveyard and hand cards; on the battlefield the owner is not tracked)
    bool youOwn = false;     ///< owned by the player resolving the effect
    bool isSource = false;   ///< the card whose effect is resolving
    bool sourceAttachedTo = false; ///< the source is attached to this card (EquippedBy, EnchantedBy)
    bool changeling = false;       ///< K:Changeling: is every creature type
    bool typesMutable = false;     ///< a static on the battlefield may change types, so type tests can't be answered
};

enum class Match
{
    No,
    Yes,
    Unknown, ///< the answer depends on types the server does not know
};

/**
 * Forge's `Valid...` card expressions, the subset the server understands: comma-separated
 * alternatives of `Base[.prop+prop...]`, e.g. `Creature`, `Artifact,Enchantment`,
 * `Permanent.nonLand+OppCtrl`. Anything else (cmcLE3, powerGE4, colors, X) makes the selector
 * unsupported, and the ability stays manual.
 */
class ValidSelector
{
public:
    static ValidSelector parse(const QString &text);

    [[nodiscard]] bool isSupported() const
    {
        return unsupported.isEmpty();
    }
    /// Parts the server can't evaluate, e.g. `cmcLE3`.
    QStringList unsupported;

    [[nodiscard]] Match matches(const CardFacts &card) const;

private:
    struct Term
    {
        QString base;
        QStringList props;
    };
    QList<Term> alternatives;

    static Match matchTerm(const Term &term, const CardFacts &card);
};

} // namespace rules

#endif
