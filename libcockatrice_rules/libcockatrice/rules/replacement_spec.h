#ifndef COCKATRICE_RULES_REPLACEMENT_SPEC_H
#define COCKATRICE_RULES_REPLACEMENT_SPEC_H

#include "card_script.h"

#include <QSet>
#include <QString>
#include <QStringList>

namespace rules
{

/**
 * Classifies one `R:` line (a replacement effect) so that the coverage tool and the server agree on
 * what it means (docs/forge-rules.md, "Replacements").
 *
 * A line is Inert (its event can never happen under automation, so it changes nothing the server
 * does), one of the applied kinds (Server_Game::applyEnterReplacements applies it when its card
 * enters by hand), or Unsupported (it keeps the face manual, and while such a card is face-up on a
 * battlefield an automated resolve that would cause one of its events is refused). More applied
 * kinds join this enum as the layer learns them.
 */
struct ReplacementSpec
{
    enum Kind
    {
        Inert,
        Unsupported,
        /// `Event$ Moved | ValidCard$ Card.Self | Destination$ Battlefield | ReplaceWith$ <SVar: DB$ Tap | Defined$ Self | ETB$ True>`
        SelfEntersTapped,
        /// `Event$ Untap | ValidCard$ Card.Self | ValidStepTurnToController$ You | Layer$ CantHappen`
        SelfDoesntUntap,
    };

    /// Events an automated resolve can cause, as a bit set (see events).
    enum EventKind
    {
        MoveEvent = 1,      ///< Moved, Destroy, Discard: cards changing zone
        DamageEvent = 2,    ///< DamageDone
        LifeGainEvent = 4,  ///< GainLife
        LifeLossEvent = 8,  ///< LifeReduced, LoseLife
        DrawEvent = 16,     ///< Draw, DrawCards
        AddCounterEvent = 32,
        CreateTokenEvent = 64,
    };

    Kind kind = Unsupported;
    QString event; ///< Event$ value, or `?` when the line did not parse.
    int events = 0; ///< EventKind bits the line reacts to; 0 for events the server never causes.
    /// The line only concerns the card carrying it (`ValidCard$ Card.Self`, `ValidTarget$ Card.Self`).
    bool selfOnly = false;
    /// `Event$ Moved` zone filters (Forge names, `Battlefield`, `Graveyard`, ...); empty means any.
    QStringList origins;
    QStringList destinations;
    QString validCard; ///< ValidCard$ (Moved) or ValidTarget$ (DamageDone), verbatim.

    /// False when a Moved line names zones that this move (Forge zone names; empty = unspecified)
    /// can't match. Other events always match.
    [[nodiscard]] bool matchesMove(const QString &origin, const QString &destination) const;
    /// Short `Event[.detail]` label for the coverage report; reasons are `replacement:` plus this.
    QString label;

    [[nodiscard]] bool isInert() const
    {
        return kind == Inert;
    }
    /// True for the kinds the server applies itself (they do not keep the face manual).
    [[nodiscard]] bool isApplied() const
    {
        return kind == SelfEntersTapped || kind == SelfDoesntUntap;
    }
    [[nodiscard]] QString reason() const
    {
        return QStringLiteral("replacement:") + label;
    }

    /// Events the server never causes: no counterspell, mana, phase or turn automation, and losing or
    /// winning is only a notice. Adding automation for one of these must move it out of this set in
    /// the same change (see also supportedApis() in script_support.cpp).
    static const QSet<QString> &inertEvents();

    static ReplacementSpec parse(const CardFace &face, const ScriptAbility &line);
};

} // namespace rules

#endif
