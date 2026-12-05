#ifndef SERVER_SBA_H
#define SERVER_SBA_H

#include <QList>
#include <QString>

class Server_Game;

namespace rules
{
class CardScriptLibrary;
}

/**
 * One advisory state-based action the board calls for (docs/rules-design-approach.md, principle 2).
 * The server only reports these; the players carry them out by hand.
 */
struct SbaFinding
{
    enum Kind
    {
        LegendRule,     ///< a player controls two or more legendary permanents with the same name
        ZeroToughness,  ///< a creature's computed toughness is 0 or less
        UnattachedAura, ///< an Aura on the battlefield is attached to nothing
        CounterCancel,  ///< a card has both +1/+1 and -1/-1 counters; amount of each would cancel
        More,           ///< the findings past the cap: amount of them were left out
    };
    Kind kind = LegendRule;
    int playerId = -1;  ///< the controller of the cards; -1 for More
    QList<int> cardIds; ///< the cards involved, in table order (empty for More)
    int amount = 0;     ///< CounterCancel: min(+1/+1, -1/-1); More: how many findings were left out
    QString reason;     ///< short human-readable description

    bool operator==(const SbaFinding &other) const
    {
        return kind == other.kind && playerId == other.playerId && cardIds == other.cardIds &&
               amount == other.amount;
    }
};

/// The most findings computeAdvisorySbas returns before one More entry stands in for the rest.
constexpr int SBA_FINDING_CAP = 25;

/**
 * Checks the live board for advisory state-based actions (plan-named-counters-and-eot-buffs.md, section D)
 * and returns what it finds, deduplicated and capped at SBA_FINDING_CAP plus one More entry. It reads the
 * board fresh on every call, keeps no state and changes nothing.
 *
 * - Legend rule: two or more face-up Legendary permanents with the same name under one controller. Not
 *   checked at all while any face-up permanent has an `IgnoreLegendRule` static.
 * - Zero toughness: a face-up creature whose P/T, as recomputePtStatics (or a player) last set it, has a
 *   toughness of 0 or less. Cards without an integer P/T are skipped. A card without a script counts as a
 *   creature when it has a P/T, as serverrules::factsOf treats it.
 * - Unattached Aura: a face-up Aura on the battlefield with no parent card. Auras that enchant a player
 *   (Curses) are skipped, since the table can't attach a card to a player.
 * - Counter cancellation: a face-up card with both named +1/+1 and -1/-1 counters. Reported only.
 *
 * Face-down cards are ignored. The legend and Aura checks skip cards without a script, and every check
 * that needs card types is skipped while a face-up static changes types, since the types the server
 * reads may then be wrong.
 */
QList<SbaFinding> computeAdvisorySbas(Server_Game *game, const rules::CardScriptLibrary &library);

#endif
