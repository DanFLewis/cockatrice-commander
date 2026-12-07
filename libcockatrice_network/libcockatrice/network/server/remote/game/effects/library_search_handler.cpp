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
#include "defined_choosers.h"
#include "../effect_support.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include "server_response_containers.h"
#include "../server_mutators.h"

#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/command_shuffle.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/link_condition.h>
#include <libcockatrice/rules/replacement_spec.h>
#include <QSet>
#include <libcockatrice/rules/valid_selector.h>
#include <libcockatrice/rules/zone_move_spec.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::nameOf;
using effectsupport::forgeZone;

namespace
{

const QString kFamily = QStringLiteral("ChangeZone");
const QString kShuffleFamily = QStringLiteral("Shuffle");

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

/// What the search does with the picked cards.
enum class SearchMode
{
    Move,     ///< to the battlefield, hand, graveyard or exile
    Remember, ///< RAMP-SEARCH: they stay in the library (revealed); the plan remembers them for the next links
    Position  ///< RAMP-SEARCH: shuffle, then put them on top (or at the bottom) of the library
};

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
                        QString _source,
                        SearchMode _mode = SearchMode::Move,
                        bool _shuffle = true,
                        int _libraryX = 0,
                        bool _announceEmpty = true)
        : game(_game), player(_player), cardIds(std::move(_cardIds)), destination(std::move(_destination)), tapped(_tapped),
          reveal(_reveal), source(std::move(_source)), mode(_mode), shuffle(_shuffle), libraryX(_libraryX),
          announceEmpty(_announceEmpty)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        Server_CardZone *deck = player->getZones().value(ZoneNames::DECK);
        Server_CardZone *to = player->getZones().value(destination);
        if (!deck || !to) {
            return;
        }
        auto shuffleLibrary = [&]() {
            Command_Shuffle command;
            command.set_zone_name(ZoneNames::DECK);
            ResponseContainer shuffleRc(0);
            player->cmdShuffle(command, shuffleRc, ges); // the shuffle event, and a revealed top card, as by hand
        };
        if (mode == SearchMode::Position && shuffle) {
            shuffleLibrary(); // "shuffle and put the card on top": the shuffle comes first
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
            if (mode != SearchMode::Remember) {
                CardToMove move;
                move.set_card_id(pos); // the library addresses cards by position
                const int x = mode == SearchMode::Position ? libraryX : 0;
                if (mutators::moveCard(player, ges, deck, {&move}, to, x, to->getName() == QLatin1String(ZoneNames::TABLE) ? kAutoTableRow : 0) != Response::RespOk) {
                    continue;
                }
            }
            ++foundCount;
            foundId = cardId;
            foundNames.append(name);
            if (mode == SearchMode::Move && destination == QLatin1String(ZoneNames::TABLE)) {
                game->applyEnterReplacements(ges);
                Server_Card *entered = to->getCard(cardId);
                if (tapped && entered && !entered->getTapped()) {
                    mutators::setCardTapped(player, ges, cardId, true, false);
                }
            }
        }
        const bool found = foundCount > 0;

        // The shuffle comes last, so the library's order says nothing about where the card was.
        if (mode == SearchMode::Move && shuffle) {
            shuffleLibrary();
        }

        ResolveUndoStep step;
        step.kind = ResolveUndoStep::Handler;
        step.handler = kFamily;
        step.playerId = player->getPlayerId();
        step.data.insert(QStringLiteral("search"), true);
        undoSteps.append(step);

        if (!found && !announceEmpty) {
            return; // a later link of a split search: the first link already announced the search
        }
        const bool movesOut = mode == SearchMode::Move;
        const bool isPublic = found && (movesOut ? (destination != QLatin1String(ZoneNames::HAND) || reveal) : reveal);
        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::LIBRARY_SEARCHED);
        notice.set_card_name(source.toStdString());
        notice.set_zone_name(destination.toStdString());
        notice.set_value(foundCount);
        notice.set_card_id(movesOut && isPublic && foundCount == 1 ? foundId : -1);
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
    SearchMode mode;
    bool shuffle;
    int libraryX;
    bool announceEmpty;
};

/// `DB$ Shuffle`: the caster shuffles their library.
class ShuffleEffect : public PlannedEffect
{
public:
    explicit ShuffleEffect(Server_Player *_player) : player(_player)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        Command_Shuffle shuffle;
        shuffle.set_zone_name(ZoneNames::DECK);
        ResponseContainer rc(0);
        player->cmdShuffle(shuffle, rc, ges);
        ResolveUndoStep step;
        step.kind = ResolveUndoStep::Handler;
        step.handler = kShuffleFamily;
        step.playerId = player->getPlayerId();
        undoSteps.append(step);
    }

private:
    Server_Player *player;
};

/// Whether a Forge boolean parameter is True; absent is false.
bool paramTrue(const rules::ScriptAbility &link, const QString &key)
{
    return link.param(key).trimmed() == QLatin1String("True");
}

} // namespace

namespace
{

/// One player's search of their own library (the whole of a `ChangeZone` out of a library for that player).
QString planSearchBy(const rules::ScriptAbility &link,
                     const rules::ZoneMoveSpec &spec,
                     const EffectPlanContext &ctx,
                     Server_Player *searcher,
                     EffectPlan &out)
{
    const QString manual = QStringLiteral("this library search is not resolved by the server yet");
    using Zone = rules::ZoneMoveSpec::Zone;
    // RAMP-SEARCH: a search may end with the cards left in the library (remembered for the next links: "reveal them, put one
    // onto the battlefield and the other into your hand") or with the pick put on top or at the bottom after the shuffle.
    SearchMode mode = SearchMode::Move;
    if (spec.destination == Zone::Library) {
        if (spec.rememberChanged && !spec.hasLibraryPosition && !spec.tapped) {
            mode = SearchMode::Remember;
        } else if (spec.hasLibraryPosition && !spec.rememberChanged && !spec.tapped &&
                   (spec.libraryPosition == 0 || spec.libraryPosition == -1)) {
            mode = SearchMode::Position;
        } else {
            return manual;
        }
    } else if (spec.destination != Zone::Battlefield && spec.destination != Zone::Hand &&
               spec.destination != Zone::Graveyard && spec.destination != Zone::Exile) {
        return manual;
    }
    int wanted = 1; // ChangeNum$: an integer, or an X / Count$ amount worked out from the board now
    if (!effectsupport::amountOf(link, QStringLiteral("ChangeNum"), ctx, &wanted, QStringLiteral("1")) || wanted < 1 ||
        !spec.defined.isEmpty()) {
        return manual;
    }
    // `Shuffle$ False` is automated only when a later link shuffles (the support check); the move itself doesn't.
    const bool shuffle = link.param(QStringLiteral("Shuffle")).trimmed() != QLatin1String("False");
    const QString destination = spec.destination == Zone::Battlefield ? QString(ZoneNames::TABLE)
                                : spec.destination == Zone::Hand       ? QString(ZoneNames::HAND)
                                : spec.destination == Zone::Graveyard  ? QString(ZoneNames::GRAVE)
                                : spec.destination == Zone::Library    ? QString(ZoneNames::DECK)
                                                                       : QString(ZoneNames::EXILE);
    Server_CardZone *deck = searcher ? searcher->getZones().value(ZoneNames::DECK) : nullptr;
    if (!deck) {
        return QStringLiteral("the library is unavailable");
    }
    const QString valid = spec.changeType.isEmpty() ? QStringLiteral("Card") : spec.changeType;
    const rules::ValidSelector selector = rules::ValidSelector::parse(valid, true);
    if (!selector.isSupported()) {
        return manual;
    }
    // cmcLEX style tests read X from the ability's SVar (xPaid, a sacrificed card's value, a land count, ...).
    std::optional<int> selectorX;
    if (selector.usesX()) {
        int xv = 0;
        if (!effectsupport::evalAmount(QStringLiteral("X"), ctx, &xv)) {
            return manual;
        }
        selectorX = xv;
    }
    // `X.IsRemembered`: the second half of a split search picks among the cards the first half remembered.
    const bool fromRemembered = valid.contains(QLatin1String("IsRemembered"));
    if (fromRemembered && (!ctx.remembered || !ctx.remembered->produced)) {
        return QStringLiteral("this picks among cards remembered by another effect, which the server doesn't keep; "
                              "resolve it by hand");
    }
    // Nothing names a library card in a message the table sees: a refusal reaches everyone.
    QList<Server_Card *> candidates;
    QSet<const Server_Card *> unchecked; // candidates the server couldn't check: offered by hand, marked
    int considered = 0;
    for (Server_Card *card : deck->getCards()) {
        if (ctx.remembered && ctx.remembered->movedFromLibrary.contains(card)) {
            continue; // an earlier link of this plan already takes it
        }
        if (fromRemembered && !ctx.remembered->cards.contains(card)) {
            continue;
        }
        rules::CardFacts facts = serverrules::factsOf(*ctx.library, card, true, false);
        facts.xValue = selectorX;
        facts.ownerKnown = true; // a library is its owner's
        facts.youOwn = true;
        facts.rememberedKnown = ctx.remembered != nullptr;
        facts.isRemembered = ctx.remembered && ctx.remembered->cards.contains(card);
        const rules::Match m = selector.matches(facts);
        ++considered;
        if (m == rules::Match::Unknown) {
            unchecked.insert(card);
            candidates.append(card);
        } else if (m == rules::Match::Yes) {
            candidates.append(card);
        }
    }
    if (effectsupport::tooManyUnchecked(int(unchecked.size()), considered)) {
        return QStringLiteral("%1 of %2 cards in the library can't be checked against %3; search by hand")
            .arg(unchecked.size())
            .arg(considered)
            .arg(valid);
    }
    if (candidates.size() > kMaxSearchOptions) {
        return QStringLiteral("more than %1 cards match; search by hand").arg(kMaxSearchOptions);
    }
    // Picking among known, remembered cards with `Mandatory$ True`: the player must take as many as the link allows.
    // Unchecked cards are never taken on the player's behalf.
    const bool mustTake = fromRemembered && link.param(QStringLiteral("Mandatory")).trimmed() == QLatin1String("True");
    const int required = mustTake ? qMin(wanted, int(candidates.size() - unchecked.size())) : 0;
    QList<Server_Card *> chosenCards;
    if (!candidates.isEmpty() && unchecked.isEmpty() && required == candidates.size()) {
        chosenCards = candidates; // nothing to choose: they all go
    } else if (!candidates.isEmpty()) {
        PromptSpec prompt;
        prompt.kind = PromptSpec::PickCards;
        prompt.responderId = searcher->getPlayerId(); // only the searcher sees the library's cards
        prompt.min = required;                        // failing to find is always allowed, unless the cards are known
        prompt.max = qMin(wanted, int(candidates.size()));
        const QString where = mode == SearchMode::Remember ? QStringLiteral("to reveal")
                              : mode == SearchMode::Position
                                  ? (spec.libraryPosition == -1 ? QStringLiteral("to put on the bottom of your library")
                                                                : QStringLiteral("to put on top of your library"))
                              : destination == QLatin1String(ZoneNames::TABLE)  ? QStringLiteral("to put onto the battlefield")
                              : destination == QLatin1String(ZoneNames::HAND)   ? QStringLiteral("to put into your hand")
                              : destination == QLatin1String(ZoneNames::GRAVE)  ? QStringLiteral("to put into your graveyard")
                                                                                : QStringLiteral("to put into exile");
        prompt.text = QStringLiteral("Search your library: choose %1 %2%3")
                          .arg(wanted == 1 ? QStringLiteral("a card") : QStringLiteral("up to %1 cards").arg(wanted), where,
                               required > 0 ? QString() : QStringLiteral(", or none")) +
                      effectsupport::uncheckedNote(int(unchecked.size()));
        for (const Server_Card *card : candidates) {
            PromptOption o;
            o.key = QStringLiteral("c%1").arg(card->getId());
            o.label = unchecked.contains(card) ? effectsupport::uncheckedLabel(card->getName()) : card->getName();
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
        if (mode != SearchMode::Move) {
            continue; // the card stays in the library: nothing leaves it
        }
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
    const bool reveal = paramTrue(link, QStringLiteral("Reveal"));
    if (ctx.remembered) {
        if (spec.rememberChanged) {
            for (Server_Card *chosen : chosenCards) {
                if (!ctx.remembered->cards.contains(chosen)) {
                    ctx.remembered->cards.append(chosen);
                }
            }
            ctx.remembered->produced = true;
            ctx.remembered->revealed = reveal;
        }
        if (mode == SearchMode::Move) {
            for (const Server_Card *chosen : chosenCards) {
                ctx.remembered->movedFromLibrary.insert(chosen);
            }
        }
    } else if (spec.rememberChanged) {
        return manual;
    }
    out.effects.append(std::make_shared<LibrarySearchEffect>(ctx.game, searcher, chosenIds, destination, spec.tapped, reveal,
                                                             nameOf(ctx.spell), mode, shuffle,
                                                             spec.libraryPosition == -1 ? -1 : 0, !fromRemembered));
    return {};
}

} // namespace

QString effecthandlers::planLibraryRemembered(const rules::ScriptAbility &link,
                                              const rules::ZoneMoveSpec &spec,
                                              const EffectPlanContext &ctx,
                                              EffectPlan &out)
{
    const QString manual = QStringLiteral("this move of remembered library cards is not resolved by the server yet");
    using Zone = rules::ZoneMoveSpec::Zone;
    if (!ctx.remembered || !ctx.remembered->produced) {
        return QStringLiteral("this moves cards remembered by another effect, which the server doesn't keep; "
                              "resolve it by hand");
    }
    if ((spec.destination != Zone::Battlefield && spec.destination != Zone::Hand &&
         spec.destination != Zone::Graveyard) ||
        !spec.changeType.isEmpty() || spec.hasLibraryPosition) {
        return manual;
    }
    const rules::LinkCondition condition = rules::LinkCondition::parse(link);
    if (!condition.isSupported() || (condition.present && !condition.onRemembered)) {
        return manual;
    }
    Server_Player *searcher = ctx.caster;
    Server_CardZone *deck = searcher ? searcher->getZones().value(ZoneNames::DECK) : nullptr;
    if (!deck) {
        return QStringLiteral("the library is unavailable");
    }
    if (condition.present) {
        int count = 0;
        for (const Server_Card *card : ctx.remembered->cards) {
            rules::CardFacts facts = serverrules::factsOf(*ctx.library, card, true, false);
            facts.ownerKnown = true;
            facts.youOwn = true;
            facts.rememberedKnown = true;
            facts.isRemembered = true;
            const rules::Match m = condition.selector.matches(facts);
            if (m == rules::Match::Unknown) {
                return QStringLiteral("a remembered card can't be checked against the condition; resolve it by hand");
            }
            if (m == rules::Match::Yes) {
                ++count;
            }
        }
        if (!condition.compare.test(count, condition.compare.value)) {
            return {}; // the condition fails: the link does nothing
        }
    }
    const QString destination = spec.destination == Zone::Battlefield ? QString(ZoneNames::TABLE)
                                : spec.destination == Zone::Graveyard ? QString(ZoneNames::GRAVE)
                                                                      : QString(ZoneNames::HAND);
    QList<int> ids;
    QList<Server_Card *> moving;
    for (Server_Card *card : ctx.remembered->cards) {
        // A library is addressed by position, so the card is found by its id (Server_CardZone::getCard takes an index
        // here). Card ids are only unique per player, so the card found there must also be this very card.
        const int pos = positionOf(deck, card->getId());
        if (ctx.remembered->movedFromLibrary.contains(card) || pos < 0 || deck->getCards().at(pos) != card) {
            continue;
        }
        if (const Server_Card *replacer = effectsupport::blockingReplacer(
                *ctx.library, ctx.players, rules::ReplacementSpec::MoveEvent, card, QStringLiteral("Library"),
                forgeZone(destination))) {
            return QStringLiteral("%1 changes where cards go; resolve it by hand").arg(nameOf(replacer));
        }
        if (destination == QLatin1String(ZoneNames::TABLE)) {
            if (const QString reason = effecthandlers::entersBattlefieldReason(ctx, card); !reason.isEmpty()) {
                return QStringLiteral("the chosen card can't be put onto the battlefield by the server; move it by hand");
            }
        }
        ids.append(card->getId());
        moving.append(card);
    }
    for (const Server_Card *card : moving) {
        ctx.remembered->movedFromLibrary.insert(card);
    }
    if (paramTrue(link, QStringLiteral("ForgetChanged"))) {
        for (const Server_Card *card : moving) {
            ctx.remembered->cards.removeAll(const_cast<Server_Card *>(card));
        }
    }
    if (!ids.isEmpty()) {
        out.effects.append(std::make_shared<LibrarySearchEffect>(ctx.game, searcher, ids, destination, spec.tapped,
                                                                 ctx.remembered->revealed, nameOf(ctx.spell),
                                                                 SearchMode::Move, paramTrue(link, QStringLiteral("Shuffle")),
                                                                 0, false));
    }
    return {};
}

QString effecthandlers::libraryUndoRefusal(const ResolveUndoStep &step)
{
    return step.data.contains(QStringLiteral("search"))
               ? QStringLiteral("a library search can't be undone: the library was shuffled")
               : QString();
}

namespace
{

/// `DB$ Shuffle | Defined$ You`: the caster shuffles. The support side is effects/library_search.cpp in the rules library.
class ShuffleHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kShuffleFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("Shuffle")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        const QString who = link.param(QStringLiteral("Defined"), QStringLiteral("You")).trimmed();
        if (ctx.targeted || who != QLatin1String("You") || !ctx.caster) {
            return QStringLiteral("this Shuffle is not resolved by the server yet");
        }
        out.effects.append(std::make_shared<ShuffleEffect>(ctx.caster));
        return {};
    }

    QString checkUndo(Server_Game *, const ResolveUndoStep &) const override
    {
        return QStringLiteral("a shuffle can't be undone: the old order is not kept");
    }

    void undo(Server_Game *, const ResolveUndoStep &, GameEventStorage &) const override
    {
    }
};

} // namespace

std::shared_ptr<PlannedEffect> effecthandlers::makeShuffleEffect(Server_Player *player)
{
    return std::make_shared<ShuffleEffect>(player);
}

std::shared_ptr<const EffectHandler> effecthandlers::makeShuffleHandler()
{
    return std::make_shared<ShuffleHandler>();
}

QString effecthandlers::planLibrarySearch(const rules::ScriptAbility &link,
                                          const rules::ZoneMoveSpec &spec,
                                          const EffectPlanContext &ctx,
                                          EffectPlan &out)
{
    const QString definedPlayer = link.param(QStringLiteral("DefinedPlayer")).trimmed();
    if (definedPlayer == QLatin1String("TargetedController")) {
        if (ctx.targets.size() > 1 || !ctx.targetController) {
            return QStringLiteral("this library search needs a targeted permanent or spell's controller");
        }
        if (ctx.targetController->getConceded()) {
            return {};
        }
        return planSearchBy(link, spec, ctx, ctx.targetController, out);
    }
    // CHANGEZONE-V5: `DefinedPlayer$ Player` (each player), `Player.Opponent` / `Player.Other` and the like: each named
    // player searches their own library and answers their own prompt.
    return effecthandlers::planForChoosers(link, ctx, [&](Server_Player *who, const EffectPlanContext &inner) {
        return planSearchBy(link, spec, inner, who, out);
    });
}
