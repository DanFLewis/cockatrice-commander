#ifndef SERVER_MANA_H
#define SERVER_MANA_H

#include <QMap>
#include <QString>
#include <QStringList>

class GameEventStorage;
class Server_Card;
class Server_Game;
class Server_Player;

namespace rules
{
class CardScriptLibrary;
}

/// One reversible mana action by a player, kept in that player's own history (plan-mana-costs.md decision 10).
/// Only TapForMana exists so far; PayCost and PoolEmptied join it in later slices.
struct ManaRecord
{
    enum Kind
    {
        TapForMana,
    } kind = TapForMana;
    int cardId = -1;            ///< the permanent that was tapped, on the player's battlefield
    QString cardName;
    QMap<int, int> counterDeltas; ///< pool counter id -> mana added
};

/// What a tap for mana did or why it did not.
struct ManaTapResult
{
    enum Status
    {
        Done,        ///< tapped and the mana added; `record` is set
        NeedsChoice, ///< nothing changed; `options` and `amount` say what to send
        Refused,     ///< nothing changed; `reason` says why
    } status = Refused;
    bool unsupported = false;  ///< Refused because the server does not model it (the client may fall back)
    QString reason;
    QStringList options;       ///< letters to choose each mana from
    int amount = 0;
    int abilityIndex = 0;
    bool restricted = false;   ///< the ability's mana is restricted; it was added as plain mana
    QString produced;          ///< letters added, in order (Done)
    ManaRecord record;
};

/**
 * Taps a permanent for mana by its Forge mana ability and adds the mana to the six stock pool counters.
 * Knows nothing about commands, so a later priority engine can call it directly.
 */
class ManaTapper
{
public:
    ManaTapper(Server_Game *game, Server_Player *player, const rules::CardScriptLibrary &library);

    /// @p card must be on the player's battlefield. @p choice is one letter per mana, or a single letter
    /// for all of them. Checks everything before changing anything.
    ManaTapResult tap(Server_Card *card, int abilityIndex, const QStringList &choice, GameEventStorage &ges) const;

    /// Pool counter id for a mana letter (W U B R G C), or -1.
    static int counterIdFor(Server_Player *player, QChar letter);

    /// Reverses @p record. Empty string on success, else the reason nothing changed.
    static QString undo(Server_Game *game, Server_Player *player, const ManaRecord &record, GameEventStorage &ges);

private:
    Server_Game *game;
    Server_Player *player;
    const rules::CardScriptLibrary &library;
};

#endif
