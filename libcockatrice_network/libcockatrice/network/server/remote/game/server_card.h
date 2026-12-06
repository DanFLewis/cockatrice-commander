/***************************************************************************
 *   Copyright (C) 2008 by Max-Wilhelm Bruker   *
 *   brukie@laptop   *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/
#ifndef SERVER_CARD_H
#define SERVER_CARD_H

#include "server_arrowtarget.h"

#include <QList>
#include <QMap>
#include <QStringList>
#include <QPointer>
#include <QString>
#include <QtGlobal>
#include <libcockatrice/utility/card_ref.h>
#include <qtmetamacros.h>

class Server_Card;
class Server_CardZone;
class Event_SetCardCounter;
class Event_SetCardAttr;
class ServerInfo_Card;
enum CardAttribute : int;

/// TRIG-CTX: one record of the event that set an offered trigger off, carried by the offer token on the stack.
/// Each field is -1 / null when the event doesn't supply it. Rules-side, TriggerScope (script_support.h) says which of
/// these a trigger mode fills, so the support check and the resolver agree.
struct TriggerEventRecord
{
    /// The player the event was about (TriggerEvent::controllerId: who drew, gained life, cast...; for a Ward offer
    /// the controller of the targeting spell). Defined$ TriggeredPlayer / TriggeredCardController, UnlessPayer$.
    int player = -1;
    /// The mana value of the triggering spell (TriggerRemembered$CardManaCost).
    int cmc = -1;
    /// The owner of the card the event was about (Defined$ TriggeredCardOwner).
    int owner = -1;
    /// Numeric magnitude of the event (life gained or lost: TriggerCount$LifeAmount).
    int amount = -1;
    /// The permanent that entered (Defined$ TriggeredCard), or the spell a Ward offer is about. A Server_Card.
    QPointer<Server_ArrowTarget> card;
    /// The spell a SpellCast trigger is about (Defined$ TriggeredSpellAbility), while it is on a stack. A Server_Card.
    QPointer<Server_ArrowTarget> spell;

    [[nodiscard]] Server_Card *cardPtr() const;
    [[nodiscard]] Server_Card *spellPtr() const;
};

class Server_Card : public Server_ArrowTarget
{
    Q_OBJECT
private:
    Server_CardZone *zone;
    int id;
    int coord_x, coord_y;
    int freeX = -1, freeY = -1;
    CardRef cardRef;
    QMap<int, int> counters;
    QMap<int, QString> counterTypes; ///< names of the counters set by name, by id (unnamed ones are absent)
    bool tapped;
    bool attacking;
    bool facedown;
    QString color;
    QString ptString;
    // Automated P/T (docs/forge-rules.md): the client's base for cards with no script P/T, and whether a
    // manual P/T edit stops the server from recomputing ptString. Both are cleared by resetState().
    QString basePT;
    bool ptOverride;
    QString annotation;
    bool destroyOnZoneChange;
    QString tokenScript; ///< Token script file name this card was made from (server-only); empty otherwise.
    bool doesntUntap;
    bool summoningSick = false; ///< not continuously controlled since its controller's turn began (rule 302.6)
    int damage = 0;
    // Name of the face showing when it is not the front face (a split half, an MDFC back, a transformed side).
    // Empty is the front face or a single-faced card. cardRef.name never changes. Cleared by resetState().
    QString activeFace;
    // The type and colour chosen for this permanent by ChooseType / ChooseColor (server/rules: statics read them as
    // `ChosenType` / `ChosenColor`). Cleared with the annotation, which also shows them as a "Chosen:" line.
    // Name of the card this permanent is a copy of (COPY-S1b), empty when it is not a copy. faceOf reads that card's
    // script instead of the card's own name. Cleared by resetState().
    QString copyOf;
    // ETB-COPY: the server dealt with this card's "enters as a copy" replacement (applied it, or the player declined,
    // or there was nothing to copy), so its printed 0/0 is not a surprise. Cleared by resetState().
    bool etbReplacementApplied = false;
    bool etbCountersApplied = false; ///< the card's `etbCounter` keywords were applied for this entry
    bool monstrous = false;          ///< a Monstrosity effect resolved on this permanent (cleared by resetState())
    QString chosenType;
    QString chosenColor;
    // CHOSEN-STATE: the cards a ChooseCard of this permanent chose and the cards imprinted on it (`Imprint$ True`,
    // `ImprintChosen$`), read as `Defined$ ChosenCard` / `Defined$ Imprinted`. Objects, not ids: a card keeps its object
    // across zone changes. Tracking state only, cleared by resetState() when this permanent leaves the battlefield.
    QList<QPointer<Server_ArrowTarget>> chosenCards;
    QList<QPointer<Server_ArrowTarget>> imprintedCards;
    // Commander format: set when the card is designated a commander. Survives zone changes
    // (unlike counters/PT/annotation, which resetState() clears) because the object persists.
    bool commander;

    Server_Card *parentCard;
    QList<Server_Card *> attachedCards;
    Server_Card *stashedCard;
    // Automated card effects, server-only (not in ServerInfo_Card): a token on a stack that stands for one of
    // its source card's triggers. offeredTrigger indexes the source face's triggers, or is -1 for any other card.
    int offeredTrigger = -1;
    QString offeredTriggerSvar; ///< ImmediateTrigger: Execute$ SVar name on the face (when offeredTrigger == kImmediateTriggerOffer)
    QPointer<Server_ArrowTarget> offeredTriggerSource; // a Server_Card; QPointer needs the complete base type
    // TRIG-CTX: what the trigger event was about (player, spell mana value, owner, amount, card, spell), in one
    // record. Filled where the offer is created (server_trigger_offers.cpp); read through getOfferedEvent() or the
    // per-field accessors below.
    TriggerEventRecord offeredEvent;
    // An ability token (Command_ActivateAbility): the index of the `A:` line on the source face, or -1. It
    // shares offeredTriggerSource with a trigger offer, and a token is one or the other.
    int offeredAbility = -1;
    // Automated payment (plan-mana-costs.md decision 9), server-only: the zone a card was put on a stack from and
    // the commander tax it owed then. Set by Server_Player::onCardBeingMoved on a move onto a stack, cleared on
    // any move off it. CostPayer reads it; nothing else is derived from it.
    QString castFromZone;
    int castTaxOwed = 0;
    // ALT-S2, server-only: the permanent came back with Unearth and is exiled at the end step or if it would leave.
    // Cleared on any move off the battlefield.
    bool unearthed = false;
    // X-PAID, server-only: the X CostPayer charged for this spell or ability token (Count$xPaid), or -1 when the
    // server didn't charge one. Set on a paid cast, cleared when it is undone, when the card goes onto a stack
    // and when it leaves the stack and the battlefield.
    int xPaid = -1;
    // ALT-S3, server-only: how many times CostPayer charged this spell's kicker (-1: unknown, the payment was by hand
    // or sent no count) and whether it charged Buyback. Cleared like xPaid.
    int timesKicked = -1;
    bool buybackPaid = false;
    // PW-LOYALTY, server-only: the game's turn epoch when a loyalty cost was last paid for this permanent (-1: never).
    // One loyalty ability per planeswalker per turn is read from it; cleared when it leaves the battlefield.
    int loyaltyPaidEpoch = -1;
    // ACTIVATION-LIMIT, server-only: activations of each activated ability (by `A:` index) in the turn whose epoch is
    // activationEpoch. A different game epoch means a new turn, so the counts read as zero.
    int activationEpoch = -1;
    QMap<int, int> activationCounts;
    // On an ability token: its activation was counted against its source and not taken back yet; `resolving` is set
    // while the resolver runs, so the token leaving the stack then is not a decline.
    int activationCountedEpoch = -1;
    bool activationCounted = false;
    bool resolving = false;

public:
    Server_Card(const CardRef &cardRef, int _id, int _coord_x, int _coord_y, Server_CardZone *_zone = nullptr);
    ~Server_Card() override;

    Server_CardZone *getZone() const
    {
        return zone;
    }
    void setZone(Server_CardZone *_zone)
    {
        zone = _zone;
    }

    int getId() const
    {
        return id;
    }
    CardRef getCardRef() const
    {
        return cardRef;
    }
    QString getProviderId() const
    {
        return cardRef.providerId;
    }
    int getX() const
    {
        return coord_x;
    }
    int getY() const
    {
        return coord_y;
    }
    QString getName() const
    {
        return cardRef.name;
    }
    const QMap<int, int> &getCounters() const
    {
        return counters;
    }
    int getCounter(int counter_id) const
    {
        return counters.value(counter_id, 0);
    }
    bool getTapped() const
    {
        return tapped;
    }
    bool getAttacking() const
    {
        return attacking;
    }
    bool getFaceDown() const
    {
        return facedown;
    }
    QString getColor() const
    {
        return color;
    }
    QString getPT() const
    {
        return ptString;
    }
    QString getBasePT() const
    {
        return basePT;
    }
    bool getPtOverride() const
    {
        return ptOverride;
    }
    QString getAnnotation() const
    {
        return annotation;
    }
    int getDamage() const
    {
        return damage;
    }
    bool getSummoningSick() const
    {
        return summoningSick;
    }
    bool getDoesntUntap() const
    {
        return doesntUntap;
    }
    bool getDestroyOnZoneChange() const
    {
        return destroyOnZoneChange;
    }
    void setCastInfo(const QString &fromZone, int taxOwed)
    {
        castFromZone = fromZone;
        castTaxOwed = taxOwed;
    }
    int getXPaid() const
    {
        return xPaid;
    }
    void setXPaid(int value)
    {
        xPaid = value;
    }
    int getLoyaltyPaidEpoch() const
    {
        return loyaltyPaidEpoch;
    }
    void setLoyaltyPaidEpoch(int epoch)
    {
        loyaltyPaidEpoch = epoch;
    }
    /// Activations of ability @p abilityIndex during turn @p epoch (0 in any other turn).
    int getActivationCount(int abilityIndex, int epoch) const
    {
        return activationEpoch == epoch ? activationCounts.value(abilityIndex, 0) : 0;
    }
    void addActivation(int abilityIndex, int epoch, int delta = 1)
    {
        if (activationEpoch != epoch) {
            activationEpoch = epoch;
            activationCounts.clear();
        }
        const int now = qMax(0, activationCounts.value(abilityIndex, 0) + delta);
        if (now == 0) {
            activationCounts.remove(abilityIndex);
        } else {
            activationCounts.insert(abilityIndex, now);
        }
    }
    bool isActivationCounted() const
    {
        return activationCounted;
    }
    int getActivationCountedEpoch() const
    {
        return activationCountedEpoch;
    }
    void setActivationCounted(bool value, int epoch = -1)
    {
        activationCounted = value;
        activationCountedEpoch = epoch;
    }
    bool isResolving() const
    {
        return resolving;
    }
    void setResolving(bool value)
    {
        resolving = value;
    }
    void clearActivations()
    {
        activationEpoch = -1;
        activationCounts.clear();
    }
    int getTimesKicked() const
    {
        return timesKicked;
    }
    bool isBuybackPaid() const
    {
        return buybackPaid;
    }
    void setKickerPaid(int kicks, bool buyback)
    {
        timesKicked = kicks;
        buybackPaid = buyback;
    }
    bool isUnearthed() const
    {
        return unearthed;
    }
    void setUnearthed(bool value)
    {
        unearthed = value;
    }
    const QString &getCastFromZone() const
    {
        return castFromZone;
    }
    int getCastTaxOwed() const
    {
        return castTaxOwed;
    }
    bool isCommander() const
    {
        return commander;
    }
    void setCommander(bool _commander)
    {
        commander = _commander;
    }
    Server_Card *getParentCard() const
    {
        return parentCard;
    }
    const QList<Server_Card *> &getAttachedCards() const
    {
        return attachedCards;
    }

    void setId(int _id)
    {
        id = _id;
    }
    void setCoords(int x, int y)
    {
        coord_x = x;
        coord_y = y;
    }
    /// FREEFORM: battlefield position in thousandths of the battlefield's size, or -1/-1 for the grid position.
    void setFreePosition(int x, int y)
    {
        freeX = x;
        freeY = y;
    }
    [[nodiscard]] bool hasFreePosition() const
    {
        return freeX >= 0 && freeY >= 0;
    }
    [[nodiscard]] int getFreeX() const
    {
        return freeX;
    }
    [[nodiscard]] int getFreeY() const
    {
        return freeY;
    }
    void setCardRef(const CardRef &_cardRef)
    {
        cardRef = _cardRef;
    }
    /**
     * @brief Sets a card counter to an exact value with clamping.
     * @param _id The counter ID.
     * @param value The desired value (clamped to [0, MAX_COUNTER_VALUE]; 0 removes the counter).
     * @param event Optional event to populate with counter state.
     * @return true if the value changed, false otherwise.
     */
    [[nodiscard]] bool setCounter(int _id, int value, Event_SetCardCounter *event = nullptr);
    /// Counter ids at or above this are allocated per card for custom named counters.
    static constexpr int FIRST_DYNAMIC_COUNTER_ID = 200;
    /// Lowercases and trims @p type and maps Forge names (P1P1, M1M1, LOYALTY...) to the canonical ones.
    static QString normalizeCounterType(const QString &type);
    /// The canonical id of a well-known counter type, or -1.
    static int canonicalCounterId(const QString &normalizedType);
    /// The name of a canonical id (100..125), or an empty string.
    static QString canonicalCounterType(int id);
    /// The name counter @p id was registered under, or an empty string for unnamed counters (including a plain id 100).
    QString getCounterType(int id) const;
    /// The id counters named @p type use on this card: canonical, one already in use, or a free dynamic id.
    /// Returns -1 for an empty or unusable name.
    int counterIdForType(const QString &type) const;
    /// Counter types by id, for every counter on the card that has a name.
    QMap<int, QString> getCounterTypes() const;
    /// Like setCounter, but for the counter named @p type. Fills id and type on @p event.
    [[nodiscard]] bool setCounterByType(const QString &type, int value, Event_SetCardCounter *event = nullptr);
    /// Sets counter @p id, remembering @p type as its name (used when copying or restoring counters).
    [[nodiscard]] bool setCounterWithType(int id, const QString &type, int value, Event_SetCardCounter *event = nullptr);
    /**
     * @brief Increments a card counter with overflow-safe arithmetic.
     * @param counterId The counter ID to modify.
     * @param delta The amount to add (may be negative for decrement).
     * @param event Optional event to populate with counter state.
     * @return true if the value changed, false otherwise.
     * @note If counter does not exist, starts from 0. Counter is removed if result is 0.
     * @note Clamps result to [0, MAX_COUNTER_VALUE].
     */
    [[nodiscard]] bool incrementCounter(int counterId, int delta, Event_SetCardCounter *event = nullptr);
    void setTapped(bool _tapped)
    {
        tapped = _tapped;
    }
    void setAttacking(bool _attacking)
    {
        attacking = _attacking;
    }
    void setFaceDown(bool _facedown)
    {
        facedown = _facedown;
    }
    void setColor(const QString &_color)
    {
        color = _color;
    }
    void setPT(const QString &_pt)
    {
        ptString = _pt;
    }
    void setBasePT(const QString &_basePT)
    {
        basePT = _basePT;
    }
    void setPtOverride(bool _ptOverride)
    {
        ptOverride = _ptOverride;
    }
    void setAnnotation(const QString &_annotation)
    {
        annotation = _annotation;
    }
    const QString &getChosenType() const
    {
        return chosenType;
    }
    const QString &getChosenColor() const
    {
        return chosenColor;
    }
    void setChosenType(const QString &value)
    {
        chosenType = value;
    }
    void setChosenColor(const QString &value)
    {
        chosenColor = value;
    }
    /// CHOSEN-STATE: the chosen / imprinted cards that still exist, in the order they were added.
    QList<Server_Card *> getChosenCards() const;
    QList<Server_Card *> getImprintedCards() const;
    void setChosenCards(const QList<Server_Card *> &cards);
    void setImprintedCards(const QList<Server_Card *> &cards);
    /// "Elf, Red": what ServerInfo_Card.chosen and the annotation's "Chosen:" line say; empty when nothing is chosen.
    QString chosenSummary() const
    {
        QStringList parts;
        for (const QString &part : {chosenType, chosenColor}) {
            if (!part.isEmpty()) {
                parts.append(part);
            }
        }
        return parts.join(QStringLiteral(", "));
    }
    const QString &getCopyOf() const
    {
        return copyOf;
    }
    void setCopyOf(const QString &value)
    {
        copyOf = value;
    }
    bool getEtbReplacementApplied() const
    {
        return etbReplacementApplied;
    }
    bool isMonstrous() const
    {
        return monstrous;
    }
    void setMonstrous(bool value)
    {
        monstrous = value;
    }
    bool getEtbCountersApplied() const
    {
        return etbCountersApplied;
    }
    void setEtbCountersApplied(bool value)
    {
        etbCountersApplied = value;
    }
    void setEtbReplacementApplied(bool value)
    {
        etbReplacementApplied = value;
    }
    const QString &getTokenScript() const
    {
        return tokenScript;
    }
    void setTokenScript(const QString &_tokenScript)
    {
        tokenScript = _tokenScript;
    }
    void setDestroyOnZoneChange(bool _destroy)
    {
        destroyOnZoneChange = _destroy;
    }
    /// Sets the marked damage, clamped to [0, MAX_COUNTER_VALUE].
    void setDamage(int _damage);
    /// True for any stack token that stands for an ability rather than a spell: a trigger offer or an
    /// activated ability (isOfferedAbility).
    bool isOfferedTrigger() const
    {
        return offeredTrigger >= 0 || offeredAbility >= 0;
    }
    bool isOfferedAbility() const
    {
        return offeredAbility >= 0;
    }
    int getOfferedAbility() const
    {
        return offeredAbility;
    }
    void setOfferedAbility(int index, Server_Card *source)
    {
        offeredAbility = index;
        offeredTriggerSource = source;
    }
    int getOfferedTrigger() const
    {
        return offeredTrigger;
    }
    const QString &getOfferedTriggerSvar() const
    {
        return offeredTriggerSvar;
    }
    void setOfferedTriggerSvar(const QString &svar)
    {
        offeredTriggerSvar = svar;
    }
    Server_Card *getOfferedTriggerSource() const
    {
        return static_cast<Server_Card *>(offeredTriggerSource.data());
    }
    const TriggerEventRecord &getOfferedEvent() const
    {
        return offeredEvent;
    }
    void setOfferedEvent(const TriggerEventRecord &event)
    {
        offeredEvent = event;
    }
    // Per-field views of offeredEvent, kept so existing readers need no change.
    int getOfferedEventPlayer() const
    {
        return offeredEvent.player;
    }
    void setOfferedEventPlayer(int playerId)
    {
        offeredEvent.player = playerId;
    }
    int getOfferedEventCmc() const
    {
        return offeredEvent.cmc;
    }
    void setOfferedEventCmc(int cmc)
    {
        offeredEvent.cmc = cmc;
    }
    int getOfferedEventOwner() const
    {
        return offeredEvent.owner;
    }
    void setOfferedEventOwner(int playerId)
    {
        offeredEvent.owner = playerId;
    }
    int getOfferedEventAmount() const
    {
        return offeredEvent.amount;
    }
    void setOfferedEventAmount(int amount)
    {
        offeredEvent.amount = amount;
    }
    Server_Card *getOfferedEventCard() const
    {
        return offeredEvent.cardPtr();
    }
    void setOfferedEventCard(Server_Card *card)
    {
        offeredEvent.card = card;
    }
    Server_Card *getOfferedEventSpell() const
    {
        return offeredEvent.spellPtr();
    }
    void setOfferedEventSpell(Server_Card *card)
    {
        offeredEvent.spell = card;
    }
    void setOfferedTrigger(int index, Server_Card *source)
    {
        offeredTrigger = index;
        offeredTriggerSource = source;
    }
    const QString &getActiveFace() const
    {
        return activeFace;
    }
    void setActiveFace(const QString &_activeFace)
    {
        activeFace = _activeFace;
    }
    void setSummoningSick(bool sick)
    {
        summoningSick = sick;
    }
    void setDoesntUntap(bool _doesntUntap)
    {
        doesntUntap = _doesntUntap;
    }
    void setParentCard(Server_Card *_parentCard);
    void addAttachedCard(Server_Card *card)
    {
        attachedCards.append(card);
    }
    void removeAttachedCard(Server_Card *card)
    {
        attachedCards.removeOne(card);
    }
    /**
     * @brief Stashes @p card inside this card, taking ownership of it: it is deleted with this
     * card unless the caller takes it back with takeStashedCard().
     * @note A token is never stashed — if @p card would be destroyed on zone change, its own
     * stashed card (if any) is kept in its place and @p card is deleted during the call.
     */
    void setStashedCard(Server_Card *card)
    {
        // setStashedCard should only be called on creation of a new card, so
        // there should never be an already existing stashed card.
        Q_ASSERT(!stashedCard);

        // Stashed cards can't themselves have stashed cards, and tokens can't
        // be stashed.
        if (card->stashedCard || card->getDestroyOnZoneChange()) {
            stashedCard = card->takeStashedCard();
            card->deleteLater();
        } else {
            stashedCard = card;
        }
    }
    Server_Card *takeStashedCard()
    {
        Server_Card *oldStashedCard = stashedCard;
        stashedCard = nullptr;
        return oldStashedCard;
    }

    void resetState(bool keepAnnotations = false);
    QString setAttribute(CardAttribute attribute, const QString &avalue, bool allCards);
    QString setAttribute(CardAttribute attribute, const QString &avalue, Event_SetCardAttr *event = nullptr);

    void getInfo(ServerInfo_Card *info);
};

inline Server_Card *TriggerEventRecord::cardPtr() const
{
    return static_cast<Server_Card *>(card.data());
}

inline Server_Card *TriggerEventRecord::spellPtr() const
{
    return static_cast<Server_Card *>(spell.data());
}

#endif
