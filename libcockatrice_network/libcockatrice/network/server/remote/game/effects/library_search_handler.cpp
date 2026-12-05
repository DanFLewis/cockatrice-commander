// A library search (SEARCH-S3): the resolve side. The support side is libcockatrice/rules/effects/library_search.cpp.
// An untargeted ChangeZone out of the caster's own library. The caster picks up to ChangeNum$ cards (one by default; an
// integer, or an X / Count$ amount worked out here) among those matching ChangeType$ through a PICK_CARDS prompt that
// only they receive (everyone else gets the prompt without options), or picks none, since failing to find is always
// allowed. The cards go to the battlefield, the hand, the graveyard or exile and the library is shuffled. Everyone sees a LIBRARY_SEARCHED notice; it names the card only where the card is public (the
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
#include <libcockatrice/protocol/pb/command_shuffle.pb.h>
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
                        QList<int> _cardIds,
                        QString _destination,
                        bool _tapped,
                        bool _reveal,
                        QString _source)
        : game(_game), player(_player), cardIds(std::move(_cardIds)), destination(std::move(_destination)), tapped(_tapped),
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
        int foundCount = 0;
        int foundId = -1;
        QStringList foundNames;
        for (const int cardId : cardIds) {
            const int pos = positionOf(deck, cardId);
            if (pos < 0) {
                continue;
            }
            Server_Card *card = deck->getCards().at(pos);
            const QString name = card->getName();
            CardToMove move;
            move.set_card_id(pos); // the library addresses cards by position
            if (player->moveCard(ges, deck, {&move}, to, 0, 0) != Response::RespOk) {
                continue;
            }
            ++foundCount;
            foundId = cardId;
            foundNames.append(name);
            if (destination == QLatin1String(ZoneNames::TABLE)) {
                game->applyEnterReplacements(ges);
                Server_Card *entered = to->getCard(cardId);
                if (tapped && entered && !entered->getTapped()) {
                    player->setCardAttrHelper(ges, player->getPlayerId(), ZoneNames::TABLE, cardId, AttrTapped,
                                              QStringLiteral("1"));
                }
            }
        }
        const bool found = foundCount > 0;

        // The shuffle comes last, so the library's order says nothing about where the card was.
        Command_Shuffle shuffle;
        shuffle.set_zone_name(ZoneNames::DECK);
        ResponseContainer shuffleRc(0);
        player->cmdShuffle(shuffle, shuffleRc, ges); // the shuffle event, and a revealed top card, as by hand

        ResolveUndoStep step;
        step.kind = ResolveUndoStep::Handler;
        step.handler = kFamily;
        step.playerId = player->getPlayerId();
        step.data.insert(QStringLiteral("search"), true);
        undoSteps.append(step);

        const bool isPublic = found && (destination != QLatin1String(ZoneNames::HAND) || reveal);
        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::LIBRARY_SEARCHED);
        notice.set_card_name(source.toStdString());
        notice.set_zone_name(destination.toStdString());
        notice.set_value(foundCount);
        notice.set_card_id(isPublic && foundCount == 1 ? foundId : -1);
        QString reason;
        if (!found) {
            reason = QStringLiteral("%1 searched their library and found nothing").arg(player->getPlayerName());
        } else if (isPublic) {
            reason = QStringLiteral("%1 searched their library and found %2").arg(player->getPlayerName(), foundNames.join(QStringLiteral(", ")));
        } else {
            reason = QStringLiteral("%1 searched their library and found %2 card(s)")
                         .arg(player->getPlayerName())
                         .arg(foundCount);
        }
        notice.set_reason(reason.toStdString());
        ges.enqueueGameEvent(notice, player->getPlayerId());
    }

private:
    Server_Game *game;
    Server_Player *player;
    QList<int> cardIds; ///< the picked cards' ids; empty when nothing is taken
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
    using Zone = rules::ZoneMoveSpec::Zone;
    if (spec.destination != Zone::Battlefield && spec.destination != Zone::Hand && spec.destination != Zone::Graveyard &&
        spec.destination != Zone::Exile) {
        return manual;
    }
    int wanted = 1; // ChangeNum$: an integer, or an X / Count$ amount worked out from the board now
    if (!effectsupport::amountOf(link, QStringLiteral("ChangeNum"), ctx, &wanted, QStringLiteral("1")) || wanted < 1 ||
        !spec.defined.isEmpty() || link.param(QStringLiteral("Shuffle")).trimmed() == QLatin1String("False")) {
        return manual;
    }
    const QString destination = spec.destination == Zone::Battlefield ? QString(ZoneNames::TABLE)
                                : spec.destination == Zone::Hand       ? QString(ZoneNames::HAND)
                                : spec.destination == Zone::Graveyard  ? QString(ZoneNames::GRAVE)
                                                                       : QString(ZoneNames::EXILE);
    const QString definedPlayer = link.param(QStringLiteral("DefinedPlayer")).trimmed();
    Server_Player *searcher = ctx.caster;
    if (definedPlayer == QLatin1String("TargetedController")) {
        if (ctx.targets.size() > 1 || !ctx.targetController) {
            return QStringLiteral("this library search needs a targeted permanent or spell's controller");
        }
        searcher = ctx.targetController;
        if (searcher->getConceded()) {
            return {};
        }
    } else if (!definedPlayer.isEmpty() && definedPlayer != QLatin1String("You")) {
        return manual;
    }
    Server_CardZone *deck = searcher ? searcher->getZones().value(ZoneNames::DECK) : nullptr;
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
    QList<Server_Card *> chosenCards;
    if (!candidates.isEmpty()) {
        PromptSpec prompt;
        prompt.kind = PromptSpec::PickCards;
        prompt.responderId = searcher->getPlayerId(); // only the searcher sees the library's cards
        prompt.min = 0;                                // failing to find is always allowed
        prompt.max = qMin(wanted, int(candidates.size()));
        prompt.text = QStringLiteral("Search your library: choose %1 to put %2, or none")
                          .arg(wanted == 1 ? QStringLiteral("a card") : QStringLiteral("up to %1 cards").arg(wanted),
                               destination == QLatin1String(ZoneNames::TABLE)  ? QStringLiteral("onto the battlefield")
                               : destination == QLatin1String(ZoneNames::HAND) ? QStringLiteral("into your hand")
                               : destination == QLatin1String(ZoneNames::GRAVE) ? QStringLiteral("into your graveyard")
                                                                                : QStringLiteral("into exile"));
        for (const Server_Card *card : candidates) {
            PromptOption o;
            o.key = QStringLiteral("c%1").arg(card->getId());
            o.label = card->getName();
            o.playerId = searcher->getPlayerId();
            o.zoneName = ZoneNames::DECK;
            o.cardId = positionOf(deck, card->getId());
            prompt.options.append(o);
        }
        QStringList keys;
        if (!ctx.ask(prompt, keys)) {
            return {}; // the resolver reports the question, or why the stored answer no longer fits
        }
        for (const QString &key : keys) {
            const int pos = positionOf(deck, key.mid(1).toInt());
            if (pos < 0) {
                return QStringLiteral("the chosen card is no longer in the library");
            }
            Server_Card *picked = deck->getCards().at(pos);
            if (!chosenCards.contains(picked)) {
                chosenCards.append(picked);
            }
        }
        if (chosenCards.size() > wanted) {
            return QStringLiteral("more cards were chosen than the search allows");
        }
    }
    QList<int> chosenIds;
    for (Server_Card *chosen : chosenCards) {
        chosenIds.append(chosen->getId());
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
    out.effects.append(std::make_shared<LibrarySearchEffect>(ctx.game, searcher, chosenIds,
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
