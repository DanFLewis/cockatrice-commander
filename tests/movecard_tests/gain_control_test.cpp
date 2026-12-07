/** @file gain_control_test.cpp
 *  @brief Tests for GainControl (CTRL-S1b): support check, permanent and until-end-of-turn control changes,
 *         the return at turn end, pruning, refusals and undo. Scripts are made-up cards.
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
#include <libcockatrice/protocol/pb/command_create_arrow.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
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
    {"threaten", "Name:Test Threaten\nManaCost:2 R\nTypes:Sorcery\n"
                 "A:SP$ GainControl | ValidTgts$ Creature | LoseControl$ EOT | Untap$ True | AddKWs$ Haste\n"},
    {"steal", "Name:Test Steal\nManaCost:3 U\nTypes:Sorcery\nA:SP$ GainControl | ValidTgts$ Creature\n"},
    {"borrow", "Name:Test Borrow\nManaCost:3 U\nTypes:Sorcery\n"
               "A:SP$ GainControl | ValidTgts$ Creature | LoseControl$ EOT\n"},
    {"aurasteal", "Name:Test Aura Steal\nManaCost:3 U\nTypes:Sorcery\n"
                  "A:SP$ GainControl | ValidTgts$ Creature | LoseControl$ LeavesPlay\n"},
    {"giver",
     "Name:Test Giver\nManaCost:3 U\nTypes:Sorcery\nA:SP$ GainControl | ValidTgts$ Opponent | Defined$ Self\n"},
    {"chainsteal", "Name:Test Chain Steal\nManaCost:3 U\nTypes:Sorcery\n"
                   "A:SP$ TargetOnly | ValidTgts$ Creature | SubAbility$ DBSteal\n"
                   "SVar:DBSteal:DB$ GainControl | Defined$ Targeted\n"},
    {"swap", "Name:Test Swap\nManaCost:3 U\nTypes:Sorcery\n"
             "A:SP$ ExchangeControl | ValidTgts$ Creature | TargetMin$ 2 | TargetMax$ 2\n"},
    {"bear", "Name:Test Bear\nManaCost:1 G\nTypes:Creature Bear\nPT:2/2\n"},
};

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Threaten", "Test Steal", "Test Borrow", "Test Aura Steal", "Test Giver",
                             "Test Chain Steal", "Test Swap", "Test Bear"}) {
        for (int i = 0; i < 4; ++i) {
            deck.addCard(name, "main");
        }
    }
    for (int i = 0; i < 30; ++i) {
        deck.addCard("Test Bear", "main");
    }
    return deck.writeToString_Native().toStdString();
}

class GainControlTest : public ::testing::Test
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

    /// Moves the first card called @p name from the library to @p zone.
    static Server_Card *put(Server_Player *player, const QString &name, const char *zone)
    {
        Server_CardZone *deck = player->getZones().value(ZoneNames::DECK);
        Server_CardZone *to = player->getZones().value(zone);
        const QList<Server_Card *> cards = deck->getCards();
        for (int i = 0; i < cards.size(); ++i) {
            if (cards[i]->getName() == name) {
                CardToMove move;
                move.set_card_id(i); // the library addresses cards by position
                GameEventStorage ges;
                EXPECT_EQ(player->moveCard(ges, deck, {&move}, to, 0, 0), Response::RespOk);
                return to->getCards().last();
            }
        }
        ADD_FAILURE() << "no " << name.toStdString();
        return nullptr;
    }

    static Response::ResponseCode resolve(Server_Player *player, Server_Card *card)
    {
        Command_ResolveCard cmd;
        cmd.set_card_id(card->getId());
        ResponseContainer rc(0);
        GameEventStorage ges;
        return player->cmdResolveCard(cmd, rc, ges);
    }

    static Response::ResponseCode undoResolve(Server_Player *player)
    {
        Command_UndoResolve cmd;
        ResponseContainer rc(0);
        GameEventStorage ges;
        return player->cmdUndoResolve(cmd, rc, ges);
    }

    static Response::ResponseCode arrow(Server_Player *player, const Server_Card *spell, const Server_Card *target)
    {
        Command_CreateArrow cmd;
        cmd.set_start_player_id(spell->getZone()->getPlayer()->getPlayerId());
        cmd.set_start_zone(ZoneNames::STACK);
        cmd.set_start_card_id(spell->getId());
        cmd.set_target_player_id(target->getZone()->getPlayer()->getPlayerId());
        cmd.set_target_zone(target->getZone()->getName().toStdString());
        cmd.set_target_card_id(target->getId());
        ResponseContainer rc(0);
        GameEventStorage ges;
        return player->cmdCreateArrow(cmd, rc, ges);
    }

    /// Casts @p spell at @p target: puts it on the stack with an arrow and resolves it.
    Response::ResponseCode castAt(Server_Player *caster, const QString &spell, Server_Card *target)
    {
        Server_Card *onStack = put(caster, spell, ZoneNames::STACK);
        (void)arrow(caster, onStack, target); // an arrow to a face-down card is refused: the resolve then has no target
        return resolve(caster, onStack);
    }

    /// Casts the two-target @p spell at @p a and @p b.
    Response::ResponseCode castAtTwo(Server_Player *caster, const QString &spell, Server_Card *a, Server_Card *b)
    {
        Server_Card *onStack = put(caster, spell, ZoneNames::STACK);
        (void)arrow(caster, onStack, a);
        (void)arrow(caster, onStack, b);
        return resolve(caster, onStack);
    }

    /// Enters a card from hand onto the battlefield by a move, as a client would, and returns it.
    Server_Card *enter(Server_Player *player, const QString &name)
    {
        Server_Card *card = put(player, name, ZoneNames::HAND);
        GameCommand command;
        auto *cmd = command.MutableExtension(Command_MoveCard::ext);
        cmd->set_start_player_id(player->getPlayerId());
        cmd->set_start_zone(ZoneNames::HAND);
        cmd->mutable_cards_to_move()->add_card()->set_card_id(card->getId());
        cmd->set_target_player_id(player->getPlayerId());
        cmd->set_target_zone(ZoneNames::TABLE);
        cmd->set_x(0);
        cmd->set_y(0);
        ResponseContainer rc(0);
        GameEventStorage ges;
        EXPECT_EQ(player->processGameCommand(command, rc, ges), Response::RespOk);
        return player->getZones().value(ZoneNames::TABLE)->getCard(card->getId());
    }

    static Server_Card *offerOn(Server_Player *player)
    {
        for (Server_Card *card : player->getZones().value(ZoneNames::STACK)->getCards()) {
            if (card->isOfferedTrigger()) {
                return card;
            }
        }
        return nullptr;
    }
};


TEST_F(GainControlTest, SupportCheck)
{
    using rules::checkAbilityLink;
    using rules::ScriptAbility;
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("SP$ GainControl | ValidTgts$ Creature")), QStringList{});
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse(
                  "SP$ GainControl | ValidTgts$ Creature | LoseControl$ EOT | Untap$ True | AddKWs$ Haste")),
              QStringList{});
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("SP$ GainControl | ValidTgts$ Creature | LoseControl$ LeavesPlay")).isEmpty());
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("SP$ GainControl | ValidTgts$ Creature | AddKWs$ Haste")).isEmpty());
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("SP$ GainControl | ValidTgts$ Opponent | Defined$ Self")).isEmpty());
    // TARGETS-NONE-2: the card comes from Defined$ when the link has no ValidTgts.
    for (const char *form : {"Self", "Targeted", "ParentTarget", "Enchanted", "Equipped", "Remembered"}) {
        EXPECT_EQ(checkAbilityLink(ScriptAbility::parse(QStringLiteral("DB$ GainControl | Defined$ %1").arg(form))),
                  QStringList{})
            << form;
    }
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("DB$ GainControl | Defined$ TriggeredCard")).isEmpty());
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("DB$ GainControl")).isEmpty());
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("SP$ GainControl | ValidTgts$ Creature | NewController$ Opponent")).isEmpty());
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("SP$ GainControl | ValidTgts$ Creature | Bogus$ 1")).isEmpty());
    EXPECT_EQ(checkAbilityLink(
                  ScriptAbility::parse("SP$ ExchangeControl | ValidTgts$ Creature | TargetMin$ 2 | TargetMax$ 2")),
              QStringList{});
    EXPECT_NE(EffectHandlerRegistry::instance().find(QStringLiteral("GainControl")), nullptr);
}

TEST_F(GainControlTest, APermanentStealMovesTheCardAndUndoGivesItBack)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    ASSERT_EQ(castAt(players[0], "Test Steal", bear), Response::RespOk);
    EXPECT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().size(), 0);
    ASSERT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().first(), bear);
    // Nothing is due back at a turn end.
    game->setActivePlayer(1);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
    ASSERT_EQ(undoResolve(players[0]), Response::RespOk);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().size(), 0);
    ASSERT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
    EXPECT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().first(), bear);
}

TEST_F(GainControlTest, ATempStealUntapsGrantsHasteAndGivesTheCardBackAtTurnEnd)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    bear->setTapped(true);
    ASSERT_EQ(castAt(players[0], "Test Threaten", bear), Response::RespOk);
    ASSERT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
    EXPECT_FALSE(bear->getTapped());
    EXPECT_TRUE(game->eotKeywordsOf(0, bear->getId()).contains("Haste"));
    game->setActivePlayer(1);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().size(), 0);
    ASSERT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
    EXPECT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().first(), bear);
    EXPECT_TRUE(game->getEotBuffs().isEmpty());
    // The turn after, nothing moves again.
    game->setActivePlayer(2);
    EXPECT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
}

TEST_F(GainControlTest, UndoOfATempStealRestoresTappedStateAndDropsTheReturn)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    bear->setTapped(true);
    ASSERT_EQ(castAt(players[0], "Test Threaten", bear), Response::RespOk);
    ASSERT_EQ(undoResolve(players[0]), Response::RespOk);
    ASSERT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
    EXPECT_TRUE(bear->getTapped());
    EXPECT_TRUE(game->getEotBuffs().isEmpty());
    // The undone return must not fire and move the card again.
    game->setActivePlayer(1);
    EXPECT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().size(), 0);
}

TEST_F(GainControlTest, ACardThatLeftIsPrunedAndUndoIsRefused)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    ASSERT_EQ(castAt(players[0], "Test Borrow", bear), Response::RespOk);
    // The taker puts it into their own graveyard by hand: undo is refused, and the turn end brings nothing back.
    Server_CardZone *table = players[0]->getZones().value(ZoneNames::TABLE);
    CardToMove move;
    move.set_card_id(bear->getId());
    GameEventStorage ges;
    ASSERT_EQ(players[0]->moveCard(ges, table, {&move}, players[0]->getZones().value(ZoneNames::GRAVE), 0, 0),
              Response::RespOk);
    EXPECT_EQ(undoResolve(players[0]), Response::RespContextError);
    game->setActivePlayer(1);
    EXPECT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().size(), 0);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::GRAVE)->getCards().size(), 2); // the spell and the bear
}

TEST_F(GainControlTest, StealingTwiceInATurnReturnsTheCardToTheFirstController)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    ASSERT_EQ(castAt(players[0], "Test Borrow", bear), Response::RespOk);
    ASSERT_EQ(castAt(players[2], "Test Borrow", bear), Response::RespOk);
    EXPECT_EQ(players[2]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
    game->setActivePlayer(1);
    EXPECT_EQ(players[2]->getZones().value(ZoneNames::TABLE)->getCards().size(), 0);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().size(), 0);
    EXPECT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
}

TEST_F(GainControlTest, UnsupportedShapesStayManual)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    EXPECT_EQ(castAt(players[0], "Test Aura Steal", bear), Response::RespContextError); // LeavesPlay duration
    EXPECT_EQ(castAt(players[0], "Test Giver", bear), Response::RespContextError);      // player target
    EXPECT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().size(), 0);
}

TEST_F(GainControlTest, ADefinedTargetedStealTakesTheEarlierLinksTargetAndUndoGivesItBack)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    ASSERT_EQ(castAt(players[0], "Test Chain Steal", bear), Response::RespOk);
    ASSERT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().first(), bear);
    ASSERT_EQ(undoResolve(players[0]), Response::RespOk);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().size(), 0);
    EXPECT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
}

TEST_F(GainControlTest, AnExchangeSwapsTwoCreaturesAndUndoSwapsThemBack)
{
    startGame();
    Server_Card *mine = put(players[0], "Test Bear", ZoneNames::TABLE);
    Server_Card *theirs = put(players[1], "Test Bear", ZoneNames::TABLE);
    ASSERT_EQ(castAtTwo(players[0], "Test Swap", mine, theirs), Response::RespOk);
    Server_CardZone *t0 = players[0]->getZones().value(ZoneNames::TABLE);
    Server_CardZone *t1 = players[1]->getZones().value(ZoneNames::TABLE);
    ASSERT_EQ(t0->getCards().size(), 1);
    ASSERT_EQ(t1->getCards().size(), 1);
    EXPECT_EQ(t0->getCards().first(), theirs);
    EXPECT_EQ(t1->getCards().first(), mine);
    ASSERT_EQ(undoResolve(players[0]), Response::RespOk);
    ASSERT_EQ(t0->getCards().size(), 1);
    ASSERT_EQ(t1->getCards().size(), 1);
    EXPECT_EQ(t0->getCards().first(), mine);
    EXPECT_EQ(t1->getCards().first(), theirs);
}

TEST_F(GainControlTest, AnExchangeOfTwoCreaturesOfOneControllerDoesNothing)
{
    startGame();
    Server_Card *a = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *b = put(players[1], "Test Bear", ZoneNames::TABLE);
    (void)castAtTwo(players[0], "Test Swap", a, b);
    EXPECT_EQ(players[1]->getZones().value(ZoneNames::TABLE)->getCards().size(), 2);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().size(), 0);
}

TEST_F(GainControlTest, AnExchangeWithATargetThatLeftDoesNothing)
{
    startGame();
    Server_Card *mine = put(players[0], "Test Bear", ZoneNames::TABLE);
    Server_Card *theirs = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *onStack = put(players[0], "Test Swap", ZoneNames::STACK);
    (void)arrow(players[0], onStack, mine);
    (void)arrow(players[0], onStack, theirs);
    Server_CardZone *t1 = players[1]->getZones().value(ZoneNames::TABLE);
    CardToMove move;
    move.set_card_id(theirs->getId());
    GameEventStorage ges;
    ASSERT_EQ(players[1]->moveCard(ges, t1, {&move}, players[1]->getZones().value(ZoneNames::GRAVE), 0, 0),
              Response::RespOk);
    (void)resolve(players[0], onStack);
    ASSERT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().size(), 1);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::TABLE)->getCards().first(), mine);
    EXPECT_EQ(t1->getCards().size(), 0);
}

} // namespace
