#ifndef COCKATRICE_RULES_ALT_CAST_SPEC_H
#define COCKATRICE_RULES_ALT_CAST_SPEC_H

#include "card_script.h"
#include "cost.h"

#include <QString>
#include <QStringList>

namespace rules
{

/// The index an offered token carries when it stands for the library search of a TypeCycling keyword (TRIG-CYCLE):
/// `kTypeCyclingOfferBase + n` for the n-th (0-based) `TypeCycling` line of the face. Above every Saga chapter and below
/// the offers of a resolved Effect (kEffectTriggerOfferBase), so the resolver tests it first.
constexpr int kTypeCyclingOfferBase = 90000;
constexpr int kTypeCyclingOfferLimit = 90032; ///< at most this many TypeCycling lines on one face
[[nodiscard]] inline bool isTypeCyclingOffer(int offeredIndex)
{
    return offeredIndex >= kTypeCyclingOfferBase && offeredIndex < kTypeCyclingOfferLimit;
}

/**
 * What one `K:` line for an alternative or additional cast says (plan-wave3.md track 14): Cycling,
 * TypeCycling (Landcycling and friends), Flashback, Unearth, Escape, Kicker, Multikicker, Buyback.
 * Parser only: nothing here casts, cycles or pays.
 *
 * Lines of any other keyword come back as None. A recognised keyword whose shape the parser does not
 * understand (an unparseable or non-mana-only cost, an extra field such as `ReduceCost$`, an Escape
 * without an exile part) keeps its kind but is not supported: the reasons say why.
 */
struct AltCastSpec
{
    enum Kind
    {
        None,        ///< not one of these keywords
        Cycling,     ///< `Cycling:<cost>`: discard this and pay the cost to draw a card
        TypeCycling, ///< `TypeCycling:<type>:<cost>`: search for a card of `cardType`
        Flashback,   ///< `Flashback:<cost>`: cast from the graveyard, then exile
        Unearth,     ///< `Unearth:<cost>`: return from the graveyard until end of turn
        Escape,      ///< `Escape:<cost with ExileFromGrave<N/..>>`: cast from the graveyard
        Kicker,      ///< `Kicker:<cost>[:<cost>]`: optional additional cost(s)
        Multikicker, ///< `Multikicker:<cost>`: optional additional cost, any number of times
        Buyback,     ///< `Buyback:<cost>`: optional additional cost; returns to hand
    };

    Kind kind = None;
    /// The activation or additional cost. Escape: without the exile part.
    Cost cost;
    /// Kicker with two costs (`Kicker:1 W:U`): the second one.
    Cost secondCost;
    bool hasSecondCost = false;
    /// TypeCycling: the card type or selector as written (`Basic`, `Plains`, `Wizard`, `Land.Artifact`).
    QString cardType;
    /// TypeCycling: free text after the cost (`artifact land`), if any.
    QString description;
    /// Escape: how many other cards to exile from the graveyard, their selector as written
    /// (`Card.Other`), and whether the amount is `X` (then exileCount is 0 and the line is unsupported).
    int exileCount = 0;
    QString exileSelector;
    /// Why the server can't use it (`cost:unknown`, `field:extra`, `escape:noexile`), for the coverage report.
    QStringList reasons;

    [[nodiscard]] bool isSupported() const
    {
        return kind != None && reasons.isEmpty();
    }

    /// TypeCycling: the library search the keyword stands for, as the `ChangeZone` link a spell would carry (`Basic` is
    /// `Land.Basic`; a selector with a dot or comma is kept). Valid only for kind TypeCycling.
    [[nodiscard]] ScriptAbility typeCyclingLink() const;

    /// Parses one `K:` value (without the `K:` prefix), as stored in CardFace::keywords.
    static AltCastSpec parse(const QString &keyword);

    /// The first supported line of @p wanted among @p face's keywords; kind None when there is none.
    static AltCastSpec firstSupported(const CardFace &face, Kind wanted);
};

/// ALT-S3: `Condition$ Kicked` on an ability link ("if this spell was kicked"). Other Condition$ values and
/// `Condition$ Kicked <n>` are not this.
[[nodiscard]] bool hasKickedCondition(const ScriptAbility &link);
/// @p link without its `Condition$ Kicked`; the server reads the gate itself and runs or skips the link.
[[nodiscard]] ScriptAbility withoutKickedCondition(const ScriptAbility &link);

} // namespace rules

#endif
