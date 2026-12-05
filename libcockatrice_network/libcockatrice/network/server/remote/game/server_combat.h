#ifndef SERVER_COMBAT_H
#define SERVER_COMBAT_H

#include <QList>
#include <QPair>
#include <QSet>
#include <QString>

class Command_ConfirmCombat;
class Command_DeclareAttacker;
class GameEventStorage;
class Server_Game;
class Server_Player;
class ServerInfo_Combat;

namespace rules
{
class CardScriptLibrary;
}

/// One attacking creature and what it attacks. Ids only: the cards stay in the players' zones, so the
/// state can't drift from the board (docs/forge-rules.md, "Drift").
struct CombatAttack
{
    int attackerPlayerId = -1;
    int attackerCardId = -1;
    int defenderPlayerId = -1;
    int defenderCardId = -1; ///< a planeswalker or battle of the defender, or -1 for the player
    QList<QPair<int, int>> blockers; ///< (player id, card id), in declaration order
};

/// The combat of the current turn. Pure bookkeeping: it never touches cards and never refuses
/// anything. The commands in the combat namespace do the checking and keep the board in step.
class CombatState
{
private:
    QList<CombatAttack> attacks;
    bool attackersConfirmed_ = false;
    bool blockersConfirmed_ = false;
    int damageStep_ = 0;
    QSet<QPair<int, int>> tappedByDeclare_;

public:
    bool isActive() const
    {
        return !attacks.isEmpty() || attackersConfirmed_ || blockersConfirmed_;
    }
    const QList<CombatAttack> &getAttacks() const
    {
        return attacks;
    }
    bool getAttackersConfirmed() const
    {
        return attackersConfirmed_;
    }
    bool getBlockersConfirmed() const
    {
        return blockersConfirmed_;
    }
    int getDamageStep() const
    {
        return damageStep_;
    }
    const QSet<QPair<int, int>> &getTappedByDeclare() const
    {
        return tappedByDeclare_;
    }
    const CombatAttack *findAttack(int attackerPlayerId, int attackerCardId) const;
    /// Adds the attack, or retargets the one by the same attacker.
    void setAttack(const CombatAttack &attack);
    void setAttackersConfirmed(bool confirmed)
    {
        attackersConfirmed_ = confirmed;
    }
    void addTappedByDeclare(int playerId, int cardId)
    {
        tappedByDeclare_.insert({playerId, cardId});
    }
    void clearTappedByDeclare()
    {
        tappedByDeclare_.clear();
    }
    /// Each of these returns whether anything changed.
    bool removeAttack(int attackerPlayerId, int attackerCardId);
    /// Forgets a card that left the battlefield: as an attacker, an attacked permanent or a blocker.
    bool removeCard(int playerId, int cardId);
    /// Forgets everything that involves a player who left the game.
    bool removePlayer(int playerId);
    bool clear();
    void fillInfo(ServerInfo_Combat *info) const;
};

/// Combat commands and the hooks that keep the combat state in step with the board. Every function
/// that changes the state sends an Event_CombatChanged snapshot through @p ges.
namespace combat
{
/// First and last phase (inclusive) in which a combat state lives: declare attackers .. end of combat.
constexpr int FIRST_PHASE = 5;
constexpr int LAST_PHASE = 8;
constexpr int DECLARE_ATTACKERS_PHASE = 5;

/// Both return the reason the command was refused, or an empty string when it ran. A refusal changes
/// nothing. @p cardName is set to the creature's name for the notice.
QString declareAttacker(Server_Game *game,
                        Server_Player *player,
                        const rules::CardScriptLibrary &library,
                        const Command_DeclareAttacker &cmd,
                        GameEventStorage &ges,
                        QString &cardName);
QString confirmCombat(Server_Game *game,
                      Server_Player *player,
                      const rules::CardScriptLibrary &library,
                      const Command_ConfirmCombat &cmd,
                      GameEventStorage &ges);

void sendChanged(Server_Game *game, GameEventStorage &ges);
/// A card left the battlefield, or a hand edit took it out of combat as an attacker (@p asAttackerOnly).
void cardLeft(Server_Game *game, GameEventStorage &ges, int playerId, int cardId, bool asAttackerOnly = false);
void playerLeft(Server_Game *game, GameEventStorage &ges, int playerId);
/// Ends the combat: forgets it, clears the attacking flag of every declared attacker and tells the clients.
void reset(Server_Game *game, GameEventStorage &ges);
/// Ends the combat after the game ended or restarted; nobody is told.
void discard(Server_Game *game);
} // namespace combat

#endif
