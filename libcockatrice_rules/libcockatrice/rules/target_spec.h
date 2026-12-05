#ifndef COCKATRICE_RULES_TARGET_SPEC_H
#define COCKATRICE_RULES_TARGET_SPEC_H

#include "valid_selector.h"

#include <QString>
#include <QStringList>

namespace rules
{

/**
 * A `ValidTgts$` expression split into the players and the cards it allows, e.g. `Any`,
 * `Player`, `Opponent`, `Creature,Player`, `Creature.OppCtrl`. `Any` is any player plus a
 * creature, planeswalker or battle. Player terms other than `Player`, `Opponent` and
 * `Player.Opponent` are unsupported, as is anything the card selector can't evaluate.
 */
struct TargetSpec
{
    enum Players
    {
        None,
        Any,
        OpponentsOnly,
    };
    Players players = None;
    bool hasCards = false;
    ValidSelector cards;
    /// The terms that allow cards, as written (`Any` included).
    QStringList cardTerms;
    /// Parts the server can't evaluate, e.g. `Player.Other` or `cmcLE3`.
    QStringList unsupported;

    static TargetSpec parse(const QString &text, bool allowX = false);

    [[nodiscard]] bool isSupported() const
    {
        return unsupported.isEmpty();
    }
};

} // namespace rules

#endif
