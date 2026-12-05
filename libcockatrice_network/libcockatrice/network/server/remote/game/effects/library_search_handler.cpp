// A library search (SEARCH-S3): the resolve side. The support side is libcockatrice/rules/effects/library_search.cpp.
// An untargeted ChangeZone out of the caster's own library. The caster picks one card among those matching
// ChangeType$ through a PICK_CARDS prompt that only they receive (everyone else gets the prompt without options),
// or picks none, since failing to find is always allowed. The card goes to the battlefield or the hand and the library
// is shuffled. Everyone sees a LIBRARY_SEARCHED notice; it names the card only where the card is public (the
// battlefield, or a hand card the script reveals).
//
// Planning reads the library and changes nothing; the pick is stored as a card id and checked against the library when
// the resolve is planned again. Undo is refused: the shuffle can't be taken back, and the pre-shuffle order is
// hidden state that is not kept.

#include "../effect_handler.h"
#include "../effect_support.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include "server_response_containers.h"

#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/event_shuffle.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/replacement_spec.h>
#include <libcockatrice/rules/valid_selector.h>
#include <libcockatrice/rules/zone_move_spec.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::nameOf;
using effectsupport::forgeZone;

namespace
{

const QString kFamily = QStringLiteral("ChangeZone");

/// The most cards one search lists in its prompt (design approach, principle 8). A library is bounded, so this is
/// above any real deck; a larger list is left to the players.
constexpr int kMaxSearchOptions = 150;

int positionOf(const Server_CardZone *deck, int cardId)
{
    const QList<Server_Card *> &cards = deck->getCards();
    for (int i = 0; i < cards.size(); ++i) {
        if (cards[i]->getId() == cardId) {
            return i;
        }
    }
    return -1;
}

/// The search itself: moves the picked card (if any), shuffles, and tells the table.
class LibrarySearchEffect : public PlannedEffect
{
public:
    LibrarySearchEffect(Server_Game *_game,
                        Server_Player *_player,
                        int _cardId,
                        QString _destination,
                        bool _tapped,
                        bool _reveal,
                        QString _source)
        : game(_game), player(_player), cardId(_cardId), destination(std::move(_destination)), tapped(_tapped),
          reveal(_reveal), source(std::move(_source))
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        Server_CardZone *deck = player->getZones().value(ZoneNames::DECK);
        Server_CardZone *to = player->getZones().value(destination);
        if (!deck || !to) {
            return;
        }
        bool found = false;
        int foundId = -1;
        QString foundName;
        const int pos = cardId >= 0 ? positionOf(deck, cardId) : -1;
        if (pos >= 0) {
            Server_Card *card = deck->getCards().at(pos);
            foundId = card->getId();
            foundName = card->getName();
            CardToMove move;
            move.set_card_id(pos); // the library addresses cards by position
            found = player->moveCard(ges, deck, {&move}, to, 0, 0) == Response::RespOk;
            if (found && destination == QLatin1String(ZoneNames::TABLE)) {
                game->applyEnterReplacements(ges);
                Server_Card *entered = to->getCard(foundId);
                if (tapped && entered && !entered->getTapped()) {
                    player->setCardAttrHelper(ges, player->getPlayerId(), ZoneNames::TABLE, foundId, AttrTapped,
                                              QStringLiteral("1"));
                }
            }
        }

        // The shuffle comes last, so the library's order says nothing about where the card was.
        deck->shuffle();
        Event_Shuffle shuffle;
        shuffle.set_zone_name(ZoneNames::DECK);
        shuffle.set_start(0);
        shuffle.set_end(-1);
        ges.enqueueGameEvent(shuffle, player->getPlayerId());
        player->revealTopCardIfNeeded(deck, ges);

        ResolveUndoStep step;
        step.kind = ResolveUndoStep::Handler;
        step.handler = kFamily;
        step.playerId = player->getPlayerId();
        step.data.insert(QStringLiteral("search"), true);
        undoSteps.append(step);

        const bool isPublic = found && (destination == QLatin1String(ZoneNames::TABLE) || reveal);
        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::LIBRARY_SEARCHED);
        notice.set_card_name(source.toStdString());
        notice.set_zone_name(destination.toStdString());
        notice.set_value(found ? 1 : 0);
        notice.set_card_id(isPublic ? foundId : -1);
        QString reason;
        if (!found) {
            reason = QStringLiteral("%1 searched their library and found nothing").arg(player->getPlayerName());
        } else if (isPublic) {
            reason = QStringLiteral("%1 searched their library and found %2").arg(player->getPlayerName(), foundName);
        } else {
            reason = QStringLiteral("%1 searched their library and found a card").arg(player->getPlayerName());
        }
        notice.set_reason(reason.toStdString());
        ges.enqueueGameEvent(notice, player->getPlayerId());
    }

private:
    Server_Game *game;
    Server_Player *player;
    int cardId; ///< the picked card's id, or -1 when nothing is taken
    QString destination;
    bool tapped;
    bool reveal;
    QString source;
};

/// Whether a Forge boolean parameter is True; absent is false.
bool paramTrue(const rules::ScriptAbility &link, const QString &key)
{
    return link.param(key).trimmed() == QLatin1String("True");
}

} // namespace

QString effecthandlers::planLibrarySearch(const rules::ScriptAbility &link,
                                          const rules::ZoneMoveSpec &spec,
                                          const EffectPlanContext &ctx,
                                          EffectPlan &out)
{
    const QString manual = QStringLiteral("this library search is not resolved by the server yet");
    if (spec.destination != rules::ZoneMoveSpec::Zone::Battlefield && spec.destination != rules::ZoneMoveSpec::Zone::Hand) {
        return manual;
    }
    if ((spec.hasChangeNum && spec.changeNum != 1) || !spec.defined.isEmpty() ||
        link.param(QStringLiteral("Shuffle")).trimmed() == QLatin1String("False")) {
        return manual;
    }
    const QString destination =
        spec.destination == rules::ZoneMoveSpec::Zone::Battlefield ? QString(ZoneNames::TABLE) : QString(ZoneNames::HAND);
    Server_Player *caster = ctx.caster;
    Server_CardZone *deck = caster ? caster->getZones().value(ZoneNames::DECK) : nullptr;
    if (!deck) {
        return QStringLiteral("the library is unavailable");
    }
    const QString valid = spec.changeType.isEmpty() ? QStringLiteral("Card") : spec.changeType;
    const rules::ValidSelector selector = rules::ValidSelector::parse(valid);
    if (!selector.isSupported()) {
        return manual;
    }
    // Nothing names a library card in a message the table sees: a refusal reaches everyone.
    QList<Server_Card *> candidates;
    for (Server_Card *card : deck->getCards()) {
        rules::CardFacts facts = serverrules::factsOf(*ctx.library, card, true, false);
        facts.ownerKnown = true; // a library is its owner's
        facts.youOwn = true;
        const rules::Match m = selector.matches(facts);
        if (m == rules::Match::Unknown) {
            return QStringLiteral("a card in the library can't be checked against %1; search by hand").arg(valid);
        }
        if (m == rules::Match::Yes) {
            candidates.append(card);
        }
    }
    if (candidates.size() > kMaxSearchOptions) {
        return QStringLiteral("more than %1 cards match; search by hand").arg(kMaxSearchOptions);
    }
    Server_Card *chosen = nullptr;
    if (!candidates.isEmpty()) {
        PromptSpec prompt;
        prompt.kind = PromptSpec::PickCards;
        prompt.responderId = caster->getPlayerId(); // only the searcher sees the library's cards
        prompt.min = 0;                              // failing to find is always allowed
        prompt.max = 1;
        prompt.text = QStringLiteral("Search your library: choose a card to put %1, or none")
                          .arg(destination == QLatin1String(ZoneNames::TABLE)
                                   ? QStringLiteral("onto the battlefield")
                                   : QStringLiteral("into your hand"));
        for (const Server_Card *card : candidates) {
            PromptOption o;
            o.key = QStringLiteral("c%1").arg(card->getId());
            o.label = card->getName();
            o.playerId = caster->getPlayerId();
            o.zoneName = ZoneNames::DECK;
            o.cardId = positionOf(deck, card->getId());
            prompt.options.append(o);
        }
        QStringList keys;
        if (!ctx.ask(prompt, keys)) {
            return {}; // the resolver reports the question, or why the stored answer no longer fits
        }
        if (!keys.isEmpty()) {
            const int id = keys.first().mid(1).toInt();
            const int pos = positionOf(deck, id);
            if (pos < 0) {
                return QStringLiteral("the chosen card is no longer in the library");
            }
            chosen = deck->getCards().at(pos);
        }
    }
    if (chosen) {
        if (const Server_Card *replacer =
                effectsupport::blockingReplacer(*ctx.library, ctx.players, rules::ReplacementSpec::MoveEvent, chosen,
                                                QStringLiteral("Library"), forgeZone(destination))) {
            return QStringLiteral("%1 changes where cards go; resolve it by hand").arg(nameOf(replacer));
        }
        if (destination == QLatin1String(ZoneNames::TABLE)) {
            if (const QString reason = effecthandlers::entersBattlefieldReason(ctx, chosen); !reason.isEmpty()) {
                return QStringLiteral("the chosen card can't be put onto the battlefield by the server; search by hand");
            }
        }
    }
    out.effects.append(std::make_shared<LibrarySearchEffect>(ctx.game, caster, chosen ? chosen->getId() : -1,
                                                             destination, spec.tapped, paramTrue(link, QStringLiteral("Reveal")),
                                                             nameOf(ctx.spell)));
    return {};
}

QString effecthandlers::libraryUndoRefusal(const ResolveUndoStep &step)
{
    return step.data.contains(QStringLiteral("search"))
               ? QStringLiteral("a library search can't be undone: the library was shuffled")
               : QString();
}
