#ifndef SERVER_TRIGGER_OFFERS_H
#define SERVER_TRIGGER_OFFERS_H

#include <QList>
#include <QPair>
#include <QPointer>
#include <QString>
#include <libcockatrice/rules/trigger_spec.h>
#include <libcockatrice/rules/valid_selector.h>

class GameEventStorage;
class QObject;
class Server_Game;

/// Something that happened during one gated command and may trigger cards. The subject is held weakly (a token
/// is destroyed on the way to the graveyard); everything a trigger needs about it is captured at event time.
struct TriggerEvent
{
    rules::TriggerSpec::Event kind = rules::TriggerSpec::Event::None;
    QPointer<QObject> subject; ///< a Server_Card
    QString name;
    QString activeFace; ///< the face the card was showing, empty for the default
    QString providerId;
    bool faceDown = false;
    bool token = false;      ///< destroyed instead of moved (a created token)
    int controllerId = -1;   ///< the battlefield the card entered or left; for Drawn and LifeGained, the player
    rules::CardFacts facts;  ///< last-known facts (for watchers, later slices)
    rules::SpellFacts spell; ///< SpellCast events: the spell as cast; controllerId is the caster
    int phase = -1;          ///< Phase events: the Cockatrice phase number that began
    int sourceControllerId = -1; ///< BecomesTarget events: who controls the spell or ability that targets; -1 unknown
    int turnPlayerId = -1;   ///< Phase and SpellCast events: whose turn it is ("your upkeep")
    // Attacks events: the subject is the attacker; controllerId is its controller.
    int defenderPlayerId = -1;           ///< the attacked player, or the controller of the attacked planeswalker
    bool defenderIsPlaneswalker = false; ///< a planeswalker was attacked (a player is the default)
    bool defenderIsBattle = false;       ///< something else was attacked (a battle, or a permanent of unknown type)
    bool attackAlone = false;            ///< the only creature declared as an attacker
    // AttackerBlocked / AttackerBlockedByCreature events: the subject is the attacker; this is one of its blockers.
    QPointer<QObject> blockerCard;   ///< the blocking Server_Card
    int blockerControllerId = -1;
    rules::CardFacts blockerFacts;   ///< the blocker's facts (blocking set)
    // DamageDone events: the subject is the source of the damage, `facts` its facts when it dealt it and
    // controllerId its controller. One event per source and damaged thing.
    bool damageToPlayer = false;     ///< a player was damaged (damagedPlayerId); otherwise a card (damagedCard)
    int damagedPlayerId = -1;        ///< the damaged player, or the controller of the damaged card
    QPointer<QObject> damagedCard;   ///< the damaged Server_Card
    rules::CardFacts damagedFacts;   ///< the damaged card's facts
    bool combatDamage = false;
    int damageBatch = 0;             ///< events of one simultaneous damage deal share it (DamageDoneOnce offers once per batch)
};

/// Turns the events of one command into offered-trigger tokens on the controllers' stacks, in creation order APNAP
/// by seat from the active player, then event order, then trigger index. Honours the flood caps. Nothing runs
/// until the controller resolves a token.
/// When @p created is given, the (player id, card id) of every token put on a stack is appended to it.
void offerTriggers(Server_Game *game,
                   const QList<TriggerEvent> &events,
                   GameEventStorage &ges,
                   QList<QPair<int, int>> *created = nullptr);

#endif
