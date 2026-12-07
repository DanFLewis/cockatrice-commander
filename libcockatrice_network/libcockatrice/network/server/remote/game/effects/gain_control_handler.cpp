// GainControl: the resolve side. The support side is libcockatrice/rules/effects/gain_control.cpp.
//
// The caster takes control of one targeted permanent: it moves from the old controller's battlefield to the
// caster's through the ordinary move primitive (so clients see a normal move, and the card leaves combat and
// loses its until-end-of-turn buffs there, as for a manual move). `Untap$ True` untaps it and, for an
// until-end-of-turn effect, `AddKWs$` grants keywords through the same until-end-of-turn buffs Pump uses.
//
// Until end of turn, the card is registered on the game's return list and the turn-ended hook
// (effecthandlers::returnGainedControl, registered in Server_Game::registerTurnHooks) gives it back. The list
// stores ids only: the (holder, card id) of the card on the taker's battlefield and the player it goes back to.
// A card that has left that battlefield (or moved again by hand, which gives it a new id) simply no longer
// matches, so its entry is dropped when the hook runs. Undo moves the card back and is refused once it has left.
//
// Generic over every card: it reads the script's GainControl link and never a card name. Anything the spec does not
// model (player targets, Defined$ cards, other durations, exchanges, control statics) stays manual.

#include "../defined_resolver.h"
#include "../effect_handler.h"
#include "../effect_support.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_mutators.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include <QVariantList>
#include <QVariantMap>
#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/control_spec.h>
#include <libcockatrice/rules/defined_spec.h>
#include <libcockatrice/rules/effect_registry.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;
using effectsupport::moveCards;

namespace
{

const QString kFamily = QStringLiteral("GainControl");
/// The game's return list, kept as a dynamic property so it lives and dies with the game.
const char *kReturnsProperty = "gainControlReturns";

struct ReturnEntry
{
    int holderId = -1; ///< whose battlefield the card is on now
    int cardId = -1;   ///< its id there
    int returnTo = -1; ///< whom it goes back to
};

QList<ReturnEntry> loadReturns(const Server_Game *game)
{
    QList<ReturnEntry> list;
    for (const QVariant &v : game->property(kReturnsProperty).toList()) {
        const QVariantMap m = v.toMap();
        list.append({m.value(QStringLiteral("holder")).toInt(), m.value(QStringLiteral("card")).toInt(),
                     m.value(QStringLiteral("to")).toInt()});
    }
    return list;
}

void saveReturns(Server_Game *game, const QList<ReturnEntry> &list)
{
    QVariantList out;
    for (const ReturnEntry &e : list) {
        out.append(QVariantMap{{QStringLiteral("holder"), e.holderId},
                               {QStringLiteral("card"), e.cardId},
                               {QStringLiteral("to"), e.returnTo}});
    }
    game->setProperty(kReturnsProperty, out);
}

/// Removes the entry for the card, returning whom it was due back to (or -1 when it had none).
int takeReturn(Server_Game *game, int holderId, int cardId)
{
    QList<ReturnEntry> list = loadReturns(game);
    for (int i = 0; i < list.size(); ++i) {
        if (list[i].holderId == holderId && list[i].cardId == cardId) {
            const int to = list[i].returnTo;
            list.removeAt(i);
            saveReturns(game, list);
            return to;
        }
    }
    return -1;
}

void addReturn(Server_Game *game, const ReturnEntry &entry)
{
    QList<ReturnEntry> list = loadReturns(game);
    list.append(entry);
    saveReturns(game, list);
}

void noteControl(GameEventStorage &ges, const Server_Card *card, int newControllerId, const char *what)
{
    Event_GameLogNotice notice;
    notice.set_notice_type(Event_GameLogNotice::CONTROL_CHANGED);
    notice.set_card_id(card->getId());
    notice.set_card_name(nameOf(card).toStdString());
    notice.set_value(newControllerId);
    notice.set_reason(what);
    ges.enqueueGameEvent(notice, newControllerId);
}

Server_CardZone *tableOf(Server_Player *player)
{
    return player ? player->getZones().value(ZoneNames::TABLE) : nullptr;
}

/// Moves @p card from @p holder's battlefield to @p to's. Returns whether it arrived (its id changed on the way).
bool giveCard(GameEventStorage &ges, Server_Player *holder, Server_Player *to, Server_Card *card)
{
    Server_CardZone *from = tableOf(holder);
    Server_CardZone *target = tableOf(to);
    if (!from || !target || from->getCard(card->getId()) != card) {
        return false;
    }
    moveCards(ges, holder, from, {card}, target, 0);
    return target->getCards().contains(card);
}

class GainControlEffect : public PlannedEffect
{
public:
    GainControlEffect(Server_Game *_game,
                      Server_Player *_taker,
                      Server_Player *_holder,
                      Server_Card *_card,
                      bool _untap,
                      bool _untilEndOfTurn,
                      QStringList _keywords,
                      QString _sourceName)
        : game(_game), taker(_taker), holder(_holder), card(_card), untap(_untap), untilEndOfTurn(_untilEndOfTurn),
          keywords(std::move(_keywords)), sourceName(std::move(_sourceName))
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        Server_CardZone *table = tableOf(holder);
        if (!table || table->getCard(card->getId()) != card) {
            return;
        }
        const int holderId = holder->getPlayerId();
        const int takerId = taker->getPlayerId();
        const bool moves = holder != taker;
        // An earlier until-end-of-turn gain of this card still due back: both end together, so the card goes
        // back to whoever it was taken from first.
        const int dueBack = takeReturnIfMoving(moves, holderId, card->getId());

        if (moves && !giveCard(ges, holder, taker, card)) {
            if (dueBack >= 0) {
                addReturn(game, {holderId, card->getId(), dueBack});
            }
            return;
        }
        ResolveUndoStep step;
        step.kind = ResolveUndoStep::Handler;
        step.handler = kFamily;
        step.playerId = takerId;
        step.cardId = card->getId();
        step.data.insert(QStringLiteral("from"), holderId);
        step.data.insert(QStringLiteral("moved"), moves);
        step.data.insert(QStringLiteral("dueBack"), dueBack);
        step.data.insert(QStringLiteral("wasTapped"), false);
        if (untap && card->getTapped()) {
            mutators::setCardTapped(taker, ges, card, false, true);
            step.data.insert(QStringLiteral("wasTapped"), true);
        }
        if (untilEndOfTurn) {
            if (moves) {
                addReturn(game, {takerId, card->getId(), dueBack >= 0 ? dueBack : holderId});
            }
            if (!keywords.isEmpty()) {
                EndOfTurnBuff buff;
                buff.targetPlayerId = takerId;
                buff.targetCardId = card->getId();
                buff.addKeywords = keywords;
                buff.sourceName = sourceName;
                game->addEotBuffs({buff});
                step.data.insert(QStringLiteral("keywords"), keywords);
                step.data.insert(QStringLiteral("source"), sourceName);
            }
        }
        if (moves) {
            noteControl(ges, card, takerId, "gained");
        }
        undoSteps.append(step);
    }

private:
    int takeReturnIfMoving(bool moves, int holderId, int cardId) const
    {
        return moves ? takeReturn(game, holderId, cardId) : -1;
    }

    Server_Game *game;
    Server_Player *taker;
    Server_Player *holder;
    Server_Card *card;
    bool untap;
    bool untilEndOfTurn;
    QStringList keywords;
    QString sourceName;
};

class GainControlHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("GainControl"), QStringLiteral("ExchangeControl")};
    }

    /// ExchangeControl names two permanents; GainControl acts on its first target only.
    bool multipleTargets() const override
    {
        return true;
    }

    /// EXCHANGE-CONTROL: two permanents swap controllers (CR 701.12). Each half is an ordinary GainControl move, so
    /// the swap shares its move, undo and event path. Both halves are checked here, before anything moves: if either
    /// permanent has left the battlefield, or the two are not controlled by different players (or lack the shared
    /// card type / different controllers the script demands), nothing happens (CR 701.12b).
    QString planExchange(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const
    {
        const rules::EffectCheck *check = rules::EffectRegistry::instance().find(QStringLiteral("ExchangeControl"));
        if (!check || !check->check || !check->check(link, false).isEmpty()) {
            return QStringLiteral("this exchange of control is done by hand");
        }
        const rules::ControlSpec spec = rules::ControlSpec::parse(link);
        QList<EffectTarget> subjects;
        if (!spec.defined.isEmpty()) {
            if (const QString reason = definedresolver::resolveCards(rules::DefinedSpec::parse(spec.defined), ctx,
                                                                     ZoneNames::TABLE, subjects);
                !reason.isEmpty()) {
                return reason;
            }
        }
        if (ctx.targeted) {
            subjects.append(ctx.targets);
        }
        if (!ctx.caster) {
            return QStringLiteral("this exchange of control is done by hand");
        }
        if (subjects.size() != 2 || !subjects[0].card || !subjects[1].card) {
            return {}; // a target was lost: the exchange doesn't happen
        }
        Server_Card *cards[2] = {subjects[0].card, subjects[1].card};
        Server_Player *holders[2] = {subjects[0].controller, subjects[1].controller};
        for (int i = 0; i < 2; ++i) {
            if (!holders[i] || cards[i]->getParentCard() || cards[i]->isOfferedTrigger()) {
                return {};
            }
            Server_CardZone *table = tableOf(holders[i]);
            if (!table || table->getCard(cards[i]->getId()) != cards[i] || (ctx.isLeaving && ctx.isLeaving(cards[i]))) {
                return {}; // no longer a legal target: nothing is exchanged
            }
        }
        if (cards[0] == cards[1] || holders[0] == holders[1]) {
            return {}; // controlled by the same player: swapping changes nothing
        }
        if (spec.sameCardType) {
            static const QStringList kinds = {QStringLiteral("Artifact"),     QStringLiteral("Creature"),
                                              QStringLiteral("Enchantment"),  QStringLiteral("Land"),
                                              QStringLiteral("Planeswalker"), QStringLiteral("Battle"),
                                              QStringLiteral("Kindred"),      QStringLiteral("Tribal")};
            const rules::CardFacts first = serverrules::factsOf(*ctx.library, cards[0], holders[0] == ctx.caster);
            const rules::CardFacts second = serverrules::factsOf(*ctx.library, cards[1], holders[1] == ctx.caster);
            if (!first.typesKnown || !second.typesKnown || first.typesMutable || second.typesMutable) {
                return QStringLiteral("the card types of the permanents are not known; exchange them by hand");
            }
            bool shared = false;
            for (const QString &kind : kinds) {
                shared = shared || (first.types.contains(kind) && second.types.contains(kind));
            }
            if (!shared) {
                return {};
            }
        }
        const QString sourceName = ctx.spell ? ctx.spell->getName() : QString();
        out.effects.append(std::make_shared<GainControlEffect>(ctx.game, holders[1], holders[0], cards[0], false, false,
                                                               QStringList(), sourceName));
        out.effects.append(std::make_shared<GainControlEffect>(ctx.game, holders[0], holders[1], cards[1], false, false,
                                                               QStringList(), sourceName));
        return {};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        if (link.api == QLatin1String("ExchangeControl")) {
            return planExchange(link, ctx, out);
        }
        if (ctx.targets.size() > 1) {
            return QStringLiteral("this change of control is done by hand");
        }
        const rules::EffectCheck *check = rules::EffectRegistry::instance().find(QStringLiteral("GainControl"));
        if (!check || !check->check ||
            !(check->checkWithSvars ? check->checkWithSvars(link, false, ctx.svars) : check->check(link, false))
                 .isEmpty()) {
            return QStringLiteral("this change of control is done by hand");
        }
        const rules::ControlSpec spec = rules::ControlSpec::parse(link);
        QList<EffectTarget> subjects;
        if (spec.validTgts.isEmpty()) {
            // TARGETS-NONE-2: Defined$ Self / Targeted / Enchanted / Equipped / Remembered.
            if (const QString reason = definedresolver::resolveCards(rules::DefinedSpec::parse(spec.defined), ctx,
                                                                      ZoneNames::TABLE, subjects);
                !reason.isEmpty()) {
                return reason;
            }
        } else {
            if (!ctx.targeted || !ctx.targetCard || !ctx.targetController || ctx.targetZone != ZoneNames::TABLE) {
                return QStringLiteral("this effect needs a permanent as its target");
            }
            subjects.append({nullptr, ctx.targetCard, ctx.targetController});
        }
        QList<std::shared_ptr<PlannedEffect>> planned;
        for (const EffectTarget &subject : subjects) {
            Server_Card *card = subject.card;
            if (!ctx.caster || (ctx.isLeaving && ctx.isLeaving(card))) {
                return QStringLiteral("%1 is leaving the battlefield; take it by hand").arg(nameOf(card));
            }
            if (card->getParentCard() || card->isOfferedTrigger()) {
                return QStringLiteral("%1 is attached to another permanent; take it by hand").arg(nameOf(card));
            }
            planned.append(std::make_shared<GainControlEffect>(
                ctx.game, ctx.caster, subject.controller, card, spec.untap,
                spec.duration == rules::ControlSpec::Duration::UntilEndOfTurn, spec.addKeywords,
                ctx.spell ? ctx.spell->getName() : QString()));
        }
        for (const auto &effect : planned) {
            out.effects.append(effect);
        }
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        Server_Player *taker = findLivePlayer(game, step.playerId);
        const Server_Card *card = tableOf(taker) ? tableOf(taker)->getCard(step.cardId) : nullptr;
        if (!card) {
            return QStringLiteral("a permanent that was taken is no longer on the battlefield you took it to");
        }
        if (step.data.value(QStringLiteral("moved")).toBool()) {
            if (!findLivePlayer(game, step.data.value(QStringLiteral("from")).toInt())) {
                return QStringLiteral("the player %1 was taken from has left the game").arg(nameOf(card));
            }
            if (card->getParentCard()) {
                return QStringLiteral("%1 has been attached since the resolve").arg(nameOf(card));
            }
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges) const override
    {
        Server_Player *taker = findLivePlayer(game, step.playerId);
        Server_Card *card = tableOf(taker)->getCard(step.cardId);
        const QStringList keywords = step.data.value(QStringLiteral("keywords")).toStringList();
        if (!keywords.isEmpty()) {
            EndOfTurnBuff buff;
            buff.targetPlayerId = step.playerId;
            buff.targetCardId = step.cardId;
            buff.addKeywords = keywords;
            buff.sourceName = step.data.value(QStringLiteral("source")).toString();
            game->removeEotBuffs({buff});
        }
        if (step.data.value(QStringLiteral("wasTapped")).toBool()) {
            mutators::setCardTapped(taker, ges, step.cardId, true, false);
        }
        if (!step.data.value(QStringLiteral("moved")).toBool()) {
            return;
        }
        takeReturn(game, step.playerId, step.cardId);
        const int fromId = step.data.value(QStringLiteral("from")).toInt();
        Server_Player *from = findLivePlayer(game, fromId);
        if (giveCard(ges, taker, from, card)) {
            const int dueBack = step.data.value(QStringLiteral("dueBack")).toInt();
            if (dueBack >= 0) {
                addReturn(game, {fromId, card->getId(), dueBack});
            }
            noteControl(ges, card, fromId, "undone");
        }
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeGainControlHandler()
{
    return std::make_shared<GainControlHandler>();
}

void effecthandlers::returnGainedControl(Server_Game &game)
{
    const QList<ReturnEntry> due = loadReturns(&game);
    if (due.isEmpty()) {
        return;
    }
    saveReturns(&game, {});
    if (!game.getAutomateCardEffects()) {
        return;
    }
    GameEventStorage ges;
    bool moved = false;
    for (const ReturnEntry &entry : due) {
        Server_Player *holder = findLivePlayer(&game, entry.holderId);
        Server_Player *to = findLivePlayer(&game, entry.returnTo);
        Server_CardZone *table = tableOf(holder);
        Server_Card *card = table ? table->getCard(entry.cardId) : nullptr;
        if (!card || !to || holder == to) {
            continue; // it left, moved again by hand, or nobody is left to give it to
        }
        if (giveCard(ges, holder, to, card)) {
            noteControl(ges, card, entry.returnTo, "returned");
            moved = true;
        }
    }
    if (moved) {
        game.recomputeStatics(ges);
        game.applyAdvisorySbas(ges);
        ges.sendToGame(&game);
    }
}
