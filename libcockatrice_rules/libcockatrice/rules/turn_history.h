#ifndef COCKATRICE_RULES_TURN_HISTORY_H
#define COCKATRICE_RULES_TURN_HISTORY_H

#include "trigger_spellcast.h"
#include "valid_selector.h"

#include <QHash>
#include <QList>
#include <QString>
#include <optional>

namespace rules
{

/// A card that changed zones this turn, as it was when it left (last-known facts).
struct TurnMove
{
    QString from; ///< the zone name left (`table`, `grave`, `hand`, ...)
    QString to;   ///< the zone name entered
    int controllerId = -1; ///< who controlled it on the battlefield side of the move, or the owner otherwise
    int ownerId = -1;      ///< -1 when not known
    CardFacts facts;       ///< typesKnown is false when the card was hidden (a face-down card, a hand or library move)
};

/// A spell cast this turn.
struct TurnCast
{
    int casterId = -1;
    SpellFacts spell;
};

/**
 * What happened this turn, for the Forge counts that look back (`Count$LifeYouGainedThisTurn`, `Count$Morbid`,
 * `Count$ThisTurnEntered_...`, `Count$ThisTurnCast_...`, `Count$YouDrewThisTurn`, `Count$AttackersDeclared`,
 * `Count$LifeOppsLostThisTurn`). The server keeps one per game, clears it when a turn begins, and restores it when a
 * resolve is undone. Plain data, so a copy is a snapshot. Anything it could not keep (more moves than kMaxEntries)
 * makes the move and cast counts unknown rather than wrong.
 */
struct TurnHistory
{
    static constexpr int kMaxEntries = 400;

    QHash<int, int> lifeGained; ///< by player id
    QHash<int, int> lifeLost;
    QHash<int, int> drawn;
    QHash<int, int> attackersDeclared; ///< creatures declared as attackers by each player
    QList<TurnMove> moves;
    QList<TurnCast> casts;
    bool movesTruncated = false;
    bool castsTruncated = false;

    void addMove(const TurnMove &move);
    void addCast(const TurnCast &cast);

    /// Moves into zone @p to (and out of @p from unless it is empty) whose card matches @p selector, as seen by
    /// @p viewerId; nullopt when a move's card could not be judged or entries were dropped.
    [[nodiscard]] std::optional<int> countMoves(const QString &to, const QString &from, const ValidSelector &selector,
                                                int viewerId) const;
    /// Whether any such move happened: true as soon as one matches, nullopt when none did but one could not be judged.
    [[nodiscard]] std::optional<bool> anyMove(const QString &to, const QString &from, const ValidSelector &selector,
                                              int viewerId) const;
    /// Spells cast by anyone this turn that match @p filter as seen by @p viewerId.
    [[nodiscard]] std::optional<int> countCasts(const SpellFilter &filter, int viewerId) const;
};

} // namespace rules

#endif
