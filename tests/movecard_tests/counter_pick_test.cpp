/** @file counter_pick_test.cpp
 *  @brief Tests for RemoveCounter (CounterType$ Any) and MoveCounter (CNT-S5): the support check, the counter-kind
 *         pick prompt, refusing a source without the counters, stale answers and undo. Scripts are made-up cards.
 *  @ingroup Tests
 */

#include "game/effect_handler.h"
#include "game/game_config.h"
#include "game/server_card.h"
#include "game/server_cardzone.h"
#include "game/server_counter.h"
#include "game/server_game.h"
#include "game/server_player.h"
#include "server_abstractuserinterface.h"
#include "server_response_containers.h"
#include "server_room.h"
#include "server_test_helpers.h"

#include <gtest/gtest.h>
#include <libcockatrice/deck_list/deck_list.h>
#include <libcockatrice/protocol/pb/command_activate_ability.pb.h>
#include <libcockatrice/protocol/pb/command_create_arrow.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_counter.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_prompt_response.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/event_prompt_closed.pb.h>
#include <libcockatrice/protocol/pb/event_prompt_request.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_prompt.pb.h>
#include <libcockatrice/protocol/pb/command_resolve_card.pb.h>
#include <libcockatrice/protocol/pb/command_undo_resolve.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_user.pb.h>
#include <libcockatrice/rng/rng_abstract.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/effect_registry.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/utility/game_role_info.h>
#include <libcockatrice/utility/zone_names.h>

RNG_Abstract *rng = nullptr; // referenced by the server_remote library

namespace
{

class LowestRng : public RNG_Abstract
{
public:
    unsigned int rand(int min, int) override
    {
        return static_cast<unsigned int>(min);
    }
};

class QuietUserInterface : public Server_AbstractUserInterface
{
public:
    QuietUserInterface(Server *_server, const ServerInfo_User &_userInfo) : Server_AbstractUserInterface(_server)
    {
        setUserInfo(_userInfo);
    }
    int getLastCommandTime() const override
    {
        return 0;
    }
    bool addSaidMessageSize(int) override
    {
        return true;
    }
    void sendProtocolItem(const Response &) override
    {
    }
    void sendProtocolItem(const SessionEvent &) override
    {
    }
    void sendProtocolItem(const GameEventContainer &) override
    {
    }
    void sendProtocolItem(const RoomEvent &) override
    {
    }
};

class ScriptedServer : public FakeServer
{
public:
    rules::CardScriptLibrary library;
    const rules::CardScriptLibrary *getCardScriptLibrary() const override
    {
        return &library;
    }
};

const char *kScripts[][2] = {
    {"strip", "Name:Test Strip\nManaCost:U\nTypes:Sorcery\n"
              "A:SP$ RemoveCounter | ValidTgts$ Creature | CounterType$ Any | CounterNum$ 2\n"},
    {"stripone", "Name:Test Strip One\nManaCost:U\nTypes:Sorcery\n"
                 "A:SP$ RemoveCounter | ValidTgts$ Creature | CounterType$ Any | CounterNum$ 1\n"},
    {"mover", "Name:Test Mover\nManaCost:1 G\nTypes:Creature Bear\nPT:2/2\n"
              "A:AB$ MoveCounter | Cost$ 0 | Source$ Self | ValidTgts$ Creature.Other | CounterType$ Any | CounterNum$ 1\n"
              "A:AB$ MoveCounter | Cost$ 0 | Source$ Self | ValidTgts$ Creature.Other | CounterType$ OIL | CounterNum$ 1\n"},
    {"bear", "Name:Test Bear\nManaCost:1 G\nTypes:Creature Bear\nPT:2/2\n"},
};

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Strip", "Test Strip", "Test Strip One", "Test Mover"}) {
        deck.addCard(name, "main");
    }
    for (int i = 0; i < 40; ++i) {
        deck.addCard("Test Bear", "main");
    }
    return deck.writeToString_Native().toStdString();
}

QList<Event_GameLogNotice> noticesOf(const GameEventStorage &ges, Event_GameLogNotice::NoticeType type)
{
    QList<Event_GameLogNotice> result;
    for (const auto *item : ges.getGameEventList()) {
        const GameEvent &event = item->getGameEvent();
        if (event.HasExtension(Event_GameLogNotice::ext) &&
            event.GetExtension(Event_GameLogNotice::ext).notice_type() == type) {
            result.append(event.GetExtension(Event_GameLogNotice::ext));
        }
    }
    return result;
}

Event_PromptRequest requestOf(const GameEventStorage &ges, bool toOthers = false)
{
    for (const auto *item : ges.getGameEventList()) {
        const GameEvent &event = item->getGameEvent();
        if (event.HasExtension(Event_PromptRequest::ext) &&
            item->getRecipients().testFlag(GameEventStorageItem::SendToOthers) == toOthers) {
            return event.GetExtension(Event_PromptRequest::ext);
        }
    }
    return {};
}

class CounterPickTest : public ::testing::Test
{
protected:
    LowestRng testRng;
    ScriptedServer server;
    Server_Room room{0, 0, "", "", "", "", false, "", {}, &server};
    ServerInfo_User users[3];
    QuietUserInterface *uis[3] = {};
    Server_Game *game = nullptr;
    Server_Player *players[3] = {};

    void SetUp() override
    {
        rng = &testRng;
        for (const auto &script : kScripts) {
            server.library.addScript(script[0], script[1]);
        }
        for (int i = 0; i < 3; ++i) {
            users[i].set_name(std::string(1, char('A' + i)));
            users[i].set_user_level(ServerInfo_User::IsRegistered);
            uis[i] = new QuietUserInterface(&server, users[i]);
        }
    }

    void TearDown() override
    {
        delete game;
        for (auto *ui : uis) {
            delete ui;
        }
        rng = nullptr;
    }

    void startGame()
    {
        GameConfig config{.creatorInfo = users[0],
                          .gameId = 1,
                          .description = QString(),
                          .password = QString(),
                          .maxPlayers = 3,
                          .gameTypes = QList<int>(),
                          .onlyBuddies = false,
                          .onlyRegistered = false,
                          .spectatorsAllowed = false,
                          .spectatorsNeedPassword = false,
                          .spectatorsCanTalk = false,
                          .spectatorsSeeEverything = false,
                          .startingLifeTotal = 40,
                          .shareDecklistsOnLoad = false,
                          .shufflePlayers = false,
                          .commanderRules = false,
                          .automateCardEffects = true};
        game = new Server_Game(config, &room);
        ResponseContainer rc(0);
        for (auto *ui : uis) {
            game->addPlayer(ui, rc, GameRoleInfo{}, false);
        }
        const auto all = game->getPlayers();
        for (int i = 0; i < 3; ++i) {
            players[i] = qobject_cast<Server_Player *>(all.value(i));
            ASSERT_NE(players[i], nullptr);
            Command_DeckSelect cmd;
            cmd.set_deck(makeDeck());
            GameEventStorage ges;
            ASSERT_EQ(players[i]->cmdDeckSelect(cmd, rc, ges), Response::RespOk);
            players[i]->setReadyStart(true);
        }
        QMetaObject::invokeMethod(game, "doStartGameIfReady", Qt::DirectConnection, Q_ARG(bool, false));
        ASSERT_TRUE(game->getGameStarted());
    }

    /// Moves the first card called @p name from the library to the stack, so only bears are left near the top.
    static Server_Card *cast(Server_Player *player, const QString &name)
    {
        Server_CardZone *deck = player->getZones().value(ZoneNames::DECK);
        Server_CardZone *stack = player->getZones().value(ZoneNames::STACK);
        const QList<Server_Card *> cards = deck->getCards();
        for (int i = 0; i < cards.size(); ++i) {
            if (cards[i]->getName() == name) {
                CardToMove move;
                move.set_card_id(i); // the library addresses cards by position
                GameEventStorage ges;
                EXPECT_EQ(player->moveCard(ges, deck, {&move}, stack, 0, 0), Response::RespOk);
                return stack->getCards().last();
            }
        }
        ADD_FAILURE() << "no " << name.toStdString();
        return nullptr;
    }

    static QList<int> ids(const Server_CardZone *zone)
    {
        QList<int> result;
        for (const Server_Card *card : zone->getCards()) {
            result.append(card->getId());
        }
        return result;
    }

    static QList<int> library(Server_Player *player)
    {
        return ids(player->getZones().value(ZoneNames::DECK));
    }

    static Response::ResponseCode resolve(Server_Player *player, Server_Card *card, GameEventStorage &ges)
    {
        Command_ResolveCard cmd;
        cmd.set_card_id(card->getId());
        ResponseContainer rc(0);
        return player->cmdResolveCard(cmd, rc, ges);
    }

    static Response::ResponseCode answer(Server_Player *player,
                                         unsigned promptId,
                                         std::initializer_list<unsigned> options,
                                         GameEventStorage &ges)
    {
        Command_PromptResponse cmd;
        cmd.set_prompt_id(promptId);
        for (unsigned o : options) {
            cmd.add_option(o);
        }
        ResponseContainer rc(0);
        return player->cmdPromptResponse(cmd, rc, ges);
    }

    static Response::ResponseCode undoResolve(Server_Player *player)
    {
        Command_UndoResolve cmd;
        ResponseContainer rc(0);
        GameEventStorage ges;
        return player->cmdUndoResolve(cmd, rc, ges);
    }

    static Server_CardZone *zone(Server_Player *player, const char *name)
    {
        return player->getZones().value(name);
    }

    /// Moves the first card called @p name from hand or library to @p to and returns it.
    static Server_Card *put(Server_Player *player, const QString &name, const char *to)
    {
        for (const char *from : {ZoneNames::HAND, ZoneNames::DECK}) {
            const QList<Server_Card *> cards = zone(player, from)->getCards();
            for (int i = 0; i < cards.size(); ++i) {
                if (cards[i]->getName() != name) {
                    continue;
                }
                const QList<Server_Card *> before = zone(player, to)->getCards();
                CardToMove move;
                move.set_card_id(qstrcmp(from, ZoneNames::DECK) == 0 ? i : cards[i]->getId());
                GameEventStorage ges;
                EXPECT_EQ(player->moveCard(ges, zone(player, from), {&move}, zone(player, to), 0, 0), Response::RespOk);
                for (Server_Card *moved : zone(player, to)->getCards()) {
                    if (!before.contains(moved)) {
                        return moved;
                    }
                }
            }
        }
        ADD_FAILURE() << "no " << name.toStdString();
        return nullptr;
    }

    static void setCounter(Server_Player *controller, Server_Card *card, const char *type, int value)
    {
        Command_SetCardCounter cmd;
        cmd.set_zone(ZoneNames::TABLE);
        cmd.set_card_id(card->getId());
        cmd.set_counter_type(type);
        cmd.set_counter_value(value);
        ResponseContainer rc(0);
        GameEventStorage ges;
        ASSERT_EQ(controller->cmdSetCardCounter(cmd, rc, ges), Response::RespOk);
    }

    static int countOf(const Server_Card *card, const char *type)
    {
        return card->getCounter(card->counterIdForType(QString::fromLatin1(type)));
    }

    static Response::ResponseCode arrow(Server_Player *player, const Server_Card *from, const Server_Card *target)
    {
        Command_CreateArrow cmd;
        cmd.set_start_player_id(from->getZone()->getPlayer()->getPlayerId());
        cmd.set_start_zone(ZoneNames::STACK);
        cmd.set_start_card_id(from->getId());
        cmd.set_target_player_id(target->getZone()->getPlayer()->getPlayerId());
        cmd.set_target_zone(target->getZone()->getName().toStdString());
        cmd.set_target_card_id(target->getId());
        ResponseContainer rc(0);
        GameEventStorage ges;
        return player->cmdCreateArrow(cmd, rc, ges);
    }

    static QString refusalOf(const GameEventStorage &ges)
    {
        const QList<Event_GameLogNotice> refused = noticesOf(ges, Event_GameLogNotice::RESOLVE_REFUSED);
        return refused.isEmpty() ? QString() : QString::fromStdString(refused.first().reason());
    }

    /// Activates ability @p index of @p card; the ability token is the new top of the caster's stack.
    static Server_Card *activate(Server_Player *player, Server_Card *card, int index)
    {
        Command_ActivateAbility cmd;
        cmd.set_card_id(card->getId());
        cmd.set_ability_index(index);
        ResponseContainer rc(0);
        GameEventStorage ges;
        EXPECT_EQ(player->cmdActivateAbility(cmd, rc, ges), Response::RespOk);
        return zone(player, ZoneNames::STACK)->getCards().last();
    }

    unsigned pendingId() const
    {
        return game->getPendingResolve() ? game->getPendingResolve()->promptId : 0;
    }
};


TEST_F(CounterPickTest, SupportCheck)
{
    using rules::checkAbilityLink;
    using rules::ScriptAbility;
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("SP$ RemoveCounter | ValidTgts$ Creature | CounterType$ Any | CounterNum$ 2")),
              QStringList{});
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ RemoveCounter | Defined$ Self | CounterType$ Any | CounterNum$ 1")),
              QStringList{});
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ MoveCounter | Source$ Self | ValidTgts$ Creature | CounterType$ P1P1 | CounterNum$ 1")),
              QStringList{});
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ MoveCounter | Defined$ Self | ValidTgts$ Creature | CounterType$ Any")),
              QStringList{});
    // A fixed-kind RemoveCounter is still the built-in one.
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("SP$ RemoveCounter | ValidTgts$ Creature | CounterType$ P1P1 | CounterNum$ 1")),
              QStringList{});
    // What stays manual, and why.
    EXPECT_TRUE(checkAbilityLink(ScriptAbility::parse("DB$ MoveCounter | Source$ Self | ValidTgts$ Creature | CounterType$ P1P1 | CounterNum$ Any"))
                    .contains(QStringLiteral("expr:MoveCounter.CounterNum")));
    EXPECT_TRUE(checkAbilityLink(ScriptAbility::parse("DB$ MoveCounter | Source$ Self | ValidTgts$ Creature | CounterType$ All"))
                    .contains(QStringLiteral("counter:MoveCounter.type")));
    EXPECT_TRUE(checkAbilityLink(ScriptAbility::parse("DB$ MoveCounter | ValidTgts$ Creature | CounterType$ P1P1"))
                    .contains(QStringLiteral("targets:MoveCounter")));
    EXPECT_TRUE(checkAbilityLink(ScriptAbility::parse("DB$ MoveCounter | Source$ ParentTarget | ValidTgts$ Creature | CounterType$ P1P1"))
                    .contains(QStringLiteral("defined:MoveCounter.Source.ParentTarget")));
    EXPECT_TRUE(checkAbilityLink(ScriptAbility::parse("SP$ RemoveCounter | ValidTgts$ Creature | CounterType$ Any | CounterNum$ 1 | UpTo$ True"))
                    .contains(QStringLiteral("param:RemoveCounter.UpTo")));
    EXPECT_NE(EffectHandlerRegistry::instance().find(QStringLiteral("MoveCounter")), nullptr);
    EXPECT_FALSE(EffectHandlerRegistry::instance().find(QStringLiteral("RemoveCounter"))->handles(
        ScriptAbility::parse("SP$ RemoveCounter | ValidTgts$ Creature | CounterType$ P1P1")));
}

TEST_F(CounterPickTest, RemoveAnyAsksForTheKindAndUndoes)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    setCounter(players[1], bear, "+1/+1", 2);
    setCounter(players[1], bear, "oil", 1);
    Server_Card *spell = put(players[0], "Test Strip One", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    const Event_PromptRequest ask = requestOf(ges);
    EXPECT_EQ(ask.prompt().kind(), ServerInfo_Prompt::PICK_MODE);
    ASSERT_EQ(ask.prompt().options_size(), 2);
    EXPECT_EQ(countOf(bear, "+1/+1"), 2); // nothing changes until answered
    // Options are the kinds on the card, in name order: "+1/+1" then "oil".
    GameEventStorage done;
    ASSERT_EQ(answer(players[0], ask.prompt().prompt_id(), {1}, done), Response::RespOk);
    EXPECT_EQ(countOf(bear, "oil"), 0);
    EXPECT_EQ(countOf(bear, "+1/+1"), 2);
    ASSERT_EQ(undoResolve(players[0]), Response::RespOk);
    EXPECT_EQ(countOf(bear, "oil"), 1);
    EXPECT_EQ(countOf(bear, "+1/+1"), 2);
}

TEST_F(CounterPickTest, RemoveTwoPicksOneAtATimeAndTakesAllWithoutAsking)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    setCounter(players[1], bear, "+1/+1", 2);
    setCounter(players[1], bear, "oil", 1);
    Server_Card *spell = put(players[0], "Test Strip", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    GameEventStorage second;
    ASSERT_EQ(answer(players[0], requestOf(ges).prompt().prompt_id(), {0}, second), Response::RespOk); // a +1/+1
    const Event_PromptRequest again = requestOf(second);
    EXPECT_EQ(again.prompt().kind(), ServerInfo_Prompt::PICK_MODE);
    EXPECT_EQ(again.prompt().options_size(), 2);
    GameEventStorage done;
    ASSERT_EQ(answer(players[0], again.prompt().prompt_id(), {0}, done), Response::RespOk); // another +1/+1
    EXPECT_EQ(countOf(bear, "+1/+1"), 0);
    EXPECT_EQ(countOf(bear, "oil"), 1);
    ASSERT_EQ(undoResolve(players[0]), Response::RespOk);
    EXPECT_EQ(countOf(bear, "+1/+1"), 2);

    // Two counters, two on the card: both go, nothing is asked.
    Server_Card *other = put(players[1], "Test Bear", ZoneNames::TABLE);
    setCounter(players[1], other, "oil", 1);
    setCounter(players[1], other, "charge", 1);
    Server_Card *spell2 = put(players[0], "Test Strip", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell2, other), Response::RespOk);
    GameEventStorage all;
    ASSERT_EQ(resolve(players[0], spell2, all), Response::RespOk) << refusalOf(all).toStdString();
    EXPECT_EQ(requestOf(all).prompt().options_size(), 0);
    EXPECT_EQ(countOf(other, "oil") + countOf(other, "charge"), 0);
}

TEST_F(CounterPickTest, RefusesWhenTheCardLacksTheCounters)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    setCounter(players[1], bear, "oil", 1);
    Server_Card *spell = put(players[0], "Test Strip", ZoneNames::STACK); // needs two
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    resolve(players[0], spell, ges);
    EXPECT_TRUE(refusalOf(ges).contains("counter")) << refusalOf(ges).toStdString();
    EXPECT_EQ(countOf(bear, "oil"), 1);
}

TEST_F(CounterPickTest, AStaleAnswerIsRefused)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    setCounter(players[1], bear, "+1/+1", 1);
    setCounter(players[1], bear, "oil", 1);
    setCounter(players[1], bear, "zeal", 1);
    Server_Card *spell = put(players[0], "Test Strip One", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk);
    const unsigned id = requestOf(ges).prompt().prompt_id();
    setCounter(players[1], bear, "oil", 0); // the kind picked from is gone
    GameEventStorage done;
    answer(players[0], id, {1}, done); // option 1 was "oil" when asked
    EXPECT_EQ(countOf(bear, "+1/+1"), 1);
    EXPECT_EQ(countOf(bear, "zeal"), 1);
    EXPECT_TRUE(refusalOf(done).contains("no longer")) << refusalOf(done).toStdString();
}

TEST_F(CounterPickTest, MoveAnyPicksTheKindAndMovesOneUndoUnit)
{
    startGame();
    Server_Card *mover = put(players[0], "Test Mover", ZoneNames::TABLE);
    Server_Card *bear = put(players[0], "Test Bear", ZoneNames::TABLE);
    setCounter(players[0], mover, "+1/+1", 1);
    setCounter(players[0], mover, "oil", 1);
    Server_Card *token = activate(players[0], mover, 0);
    ASSERT_EQ(arrow(players[0], token, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], token, ges), Response::RespOk) << refusalOf(ges).toStdString();
    const Event_PromptRequest ask = requestOf(ges);
    ASSERT_EQ(ask.prompt().kind(), ServerInfo_Prompt::PICK_MODE);
    GameEventStorage done;
    ASSERT_EQ(answer(players[0], ask.prompt().prompt_id(), {1}, done), Response::RespOk);
    EXPECT_EQ(countOf(mover, "oil"), 0);
    EXPECT_EQ(countOf(bear, "oil"), 1);
    EXPECT_EQ(countOf(mover, "+1/+1"), 1);
    ASSERT_EQ(undoResolve(players[0]), Response::RespOk);
    EXPECT_EQ(countOf(mover, "oil"), 1);
    EXPECT_EQ(countOf(bear, "oil"), 0);
}

TEST_F(CounterPickTest, MoveFixedKindNeedsNoPromptAndRefusesWithoutIt)
{
    startGame();
    Server_Card *mover = put(players[0], "Test Mover", ZoneNames::TABLE);
    Server_Card *bear = put(players[0], "Test Bear", ZoneNames::TABLE);
    setCounter(players[0], mover, "+1/+1", 1);
    Server_Card *refused = activate(players[0], mover, 1); // OIL: the source has none
    ASSERT_EQ(arrow(players[0], refused, bear), Response::RespOk);
    GameEventStorage ges;
    resolve(players[0], refused, ges);
    EXPECT_TRUE(refusalOf(ges).contains("oil")) << refusalOf(ges).toStdString();
    EXPECT_EQ(countOf(bear, "oil"), 0);
    setCounter(players[0], mover, "oil", 1);
    GameEventStorage ok;
    ASSERT_EQ(resolve(players[0], refused, ok), Response::RespOk) << refusalOf(ok).toStdString();
    EXPECT_EQ(countOf(bear, "oil"), 1);
    EXPECT_EQ(countOf(mover, "oil"), 0);
    EXPECT_EQ(countOf(mover, "+1/+1"), 1);
}

} // namespace
