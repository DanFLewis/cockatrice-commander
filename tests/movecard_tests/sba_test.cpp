/** @file sba_test.cpp
 *  @brief Tests for computeAdvisorySbas: advisory state-based actions read from the board.
 *         Has its own scripts and deck; scripts are made-up cards in Forge syntax.
 *  @ingroup Tests
 */

#include "game/game_config.h"
#include "game/server_card.h"
#include "game/server_cardzone.h"
#include "game/server_game.h"
#include "game/server_player.h"
#include "game/server_sba.h"
#include "server_abstractuserinterface.h"
#include "server_response_containers.h"
#include "server_room.h"
#include "server_test_helpers.h"

#include <QList>
#include <QString>
#include <gtest/gtest.h>
#include <libcockatrice/deck_list/deck_list.h>
#include <libcockatrice/protocol/pb/command_attach_card.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_counter.pb.h>
#include <libcockatrice/protocol/pb/game_commands.pb.h>
#include <libcockatrice/protocol/pb/response.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_user.pb.h>
#include <libcockatrice/rng/rng_abstract.h>
#include <libcockatrice/rules/card_script_library.h>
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

/// A server with a card script library, as Servatrice has when game/forge_cardsfolder is set.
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
    {"bear", "Name:Test Bear\nManaCost:1 G\nTypes:Creature Bear\nPT:2/2\n"},
    {"legend", "Name:Test Legend\nManaCost:1 W\nTypes:Legendary Creature Human\nPT:3/3\n"},
    {"other legend", "Name:Test Other Legend\nManaCost:1 W\nTypes:Legendary Creature Human\nPT:1/1\n"},
    {"mirror", "Name:Test Mirror\nManaCost:3\nTypes:Artifact\n"
               "S:Mode$ IgnoreLegendRule | ValidCard$ Permanent.YouCtrl | Description$ No legend rule.\n"},
    {"aura", "Name:Test Aura\nManaCost:W\nTypes:Enchantment Aura\nK:Enchant:Creature\n"
             "A:SP$ Attach | Cost$ W | ValidTgts$ Creature | AILogic$ Pump\n"},
    {"curse", "Name:Test Curse\nManaCost:R\nTypes:Enchantment Aura Curse\nK:Enchant:Player\n"
              "A:SP$ Attach | Cost$ R | ValidTgts$ Player | AILogic$ Curse\n"},
    {"star", "Name:Test Star\nManaCost:3\nTypes:Creature Elemental\nPT:*/*\n"},
    {"shifter", "Name:Test Shifter\nManaCost:2\nTypes:Enchantment\n"
                "S:Mode$ Continuous | Affected$ Creature | AddType$ Artifact\n"},
    {"forest", "Name:Forest\nTypes:Basic Land Forest\n"},
};

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Bear", "Test Bear", "Test Legend", "Test Legend", "Test Legend",
                             "Test Other Legend", "Test Mirror", "Test Aura", "Test Aura", "Test Curse", "Test Star",
                             "Test Shifter"}) {
        deck.addCard(name, "main");
    }
    for (int i = 0; i < 30; ++i) {
        deck.addCard("Forest", "main");
    }
    return deck.writeToString_Native().toStdString();
}

class SbaTest : public ::testing::Test
{
protected:
    LowestRng testRng;
    ScriptedServer server;
    Server_Room room{0, 0, "", "", "", "", false, "", {}, &server};
    ServerInfo_User users[2];
    QuietUserInterface *uis[2] = {};
    Server_Game *game = nullptr;
    Server_Player *players[2] = {};
    ResponseContainer rc{0};

    void SetUp() override
    {
        rng = &testRng;
        for (const auto &[path, text] : kScripts) {
            server.library.addScript(path, text);
        }
        for (int i = 0; i < 2; ++i) {
            users[i].set_name(std::string(1, char('A' + i)));
            users[i].set_user_level(ServerInfo_User::IsRegistered);
            uis[i] = new QuietUserInterface(&server, users[i]);
        }
        startGame();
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
                          .maxPlayers = 2,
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
        for (auto *ui : uis) {
            game->addPlayer(ui, rc, GameRoleInfo{}, false);
        }
        const auto all = game->getPlayers();
        for (int i = 0; i < 2; ++i) {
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

    static Server_CardZone *zone(Server_Player *player, const char *name)
    {
        return player->getZones().value(name, nullptr);
    }

    Response::ResponseCode send(Server_Player *player, const GameCommand &command)
    {
        GameEventStorage ges;
        return player->processGameCommand(command, rc, ges);
    }

    /// Moves a card between zones with a client's Command_MoveCard, so the server recomputes afterwards.
    Server_Card *move(Server_Player *player, Server_Card *card, const char *toZone)
    {
        GameCommand command;
        auto *cmd = command.MutableExtension(Command_MoveCard::ext);
        cmd->set_start_player_id(player->getPlayerId());
        cmd->set_start_zone(card->getZone()->getName().toStdString());
        cmd->set_target_player_id(player->getPlayerId());
        cmd->set_target_zone(toZone);
        cmd->set_x(0);
        cmd->set_y(0);
        cmd->mutable_cards_to_move()->add_card()->set_card_id(card->getId());
        const QList<Server_Card *> before = zone(player, toZone)->getCards();
        EXPECT_EQ(send(player, command), Response::RespOk);
        for (Server_Card *moved : zone(player, toZone)->getCards()) {
            if (!before.contains(moved)) {
                return moved;
            }
        }
        return nullptr;
    }

    /// Takes the first card called @p name from hand or library to the battlefield.
    Server_Card *put(Server_Player *player, const QString &name)
    {
        Server_Card *inHand = nullptr;
        for (Server_Card *card : zone(player, ZoneNames::HAND)->getCards()) {
            if (card->getName() == name) {
                inHand = card;
                break;
            }
        }
        if (!inHand) {
            const QList<Server_Card *> deck = zone(player, ZoneNames::DECK)->getCards();
            for (int i = 0; i < deck.size() && !inHand; ++i) {
                if (deck[i]->getName() == name) {
                    const QList<Server_Card *> before = zone(player, ZoneNames::HAND)->getCards();
                    CardToMove cardMove;
                    cardMove.set_card_id(i);
                    GameEventStorage ges;
                    EXPECT_EQ(player->moveCard(ges, zone(player, ZoneNames::DECK), {&cardMove},
                                               zone(player, ZoneNames::HAND), 0, 0),
                              Response::RespOk);
                    for (Server_Card *moved : zone(player, ZoneNames::HAND)->getCards()) {
                        if (!before.contains(moved)) {
                            inHand = moved;
                        }
                    }
                }
            }
        }
        if (!inHand) {
            ADD_FAILURE() << "no " << name.toStdString();
            return nullptr;
        }
        return move(player, inHand, ZoneNames::TABLE);
    }

    void attach(Server_Player *owner, Server_Card *aura, Server_Card *target)
    {
        Command_AttachCard cmd;
        cmd.set_start_zone(ZoneNames::TABLE);
        cmd.set_card_id(aura->getId());
        cmd.set_target_player_id(target->getZone()->getPlayer()->getPlayerId());
        cmd.set_target_zone(ZoneNames::TABLE);
        cmd.set_target_card_id(target->getId());
        GameEventStorage ges;
        ASSERT_EQ(owner->cmdAttachCard(cmd, rc, ges), Response::RespOk);
    }

    /// Sets a named counter with a client's Command_SetCardCounter, so the server recomputes P/T afterwards.
    void counter(Server_Player *player, Server_Card *card, const char *type, int value)
    {
        GameCommand command;
        auto *cmd = command.MutableExtension(Command_SetCardCounter::ext);
        cmd->set_zone(ZoneNames::TABLE);
        cmd->set_card_id(card->getId());
        cmd->set_counter_type(type);
        cmd->set_counter_value(value);
        ASSERT_EQ(send(player, command), Response::RespOk);
    }

    QList<SbaFinding> sbas()
    {
        return computeAdvisorySbas(game, server.library);
    }

    QList<SbaFinding> sbasOfKind(SbaFinding::Kind kind)
    {
        QList<SbaFinding> out;
        for (const SbaFinding &finding : sbas()) {
            if (finding.kind == kind) {
                out.append(finding);
            }
        }
        return out;
    }
};

TEST_F(SbaTest, EmptyBoardHasNoFindings)
{
    EXPECT_TRUE(sbas().isEmpty());
    put(players[0], "Test Bear");
    put(players[1], "Forest");
    EXPECT_TRUE(sbas().isEmpty());
}

TEST_F(SbaTest, LegendRuleNamesTheDuplicates)
{
    Server_Card *a = put(players[0], "Test Legend");
    EXPECT_TRUE(sbasOfKind(SbaFinding::LegendRule).isEmpty());
    Server_Card *b = put(players[0], "Test Legend");
    const QList<SbaFinding> got = sbasOfKind(SbaFinding::LegendRule);
    ASSERT_EQ(got.size(), 1);
    EXPECT_EQ(got[0].playerId, players[0]->getPlayerId());
    EXPECT_EQ(got[0].cardIds, (QList<int>{a->getId(), b->getId()}));
    EXPECT_TRUE(got[0].reason.contains("Test Legend"));
    Server_Card *c = put(players[0], "Test Legend");
    const QList<SbaFinding> three = sbasOfKind(SbaFinding::LegendRule);
    ASSERT_EQ(three.size(), 1); // one finding per name, not one per pair
    EXPECT_EQ(three[0].cardIds, (QList<int>{a->getId(), b->getId(), c->getId()}));
}

TEST_F(SbaTest, LegendRuleIsPerControllerAndPerName)
{
    put(players[0], "Test Legend");
    put(players[1], "Test Legend");
    put(players[0], "Test Other Legend");
    put(players[0], "Test Bear");
    put(players[0], "Test Bear"); // not legendary
    EXPECT_TRUE(sbasOfKind(SbaFinding::LegendRule).isEmpty());
}

TEST_F(SbaTest, LegendRuleSkippedWhileSomethingDisablesIt)
{
    put(players[0], "Test Legend");
    put(players[0], "Test Legend");
    Server_Card *mirror = put(players[0], "Test Mirror");
    EXPECT_TRUE(sbasOfKind(SbaFinding::LegendRule).isEmpty());
    mirror->setFaceDown(true); // a face-down permanent has no abilities
    EXPECT_EQ(sbasOfKind(SbaFinding::LegendRule).size(), 1);
}

TEST_F(SbaTest, ZeroToughnessFromMinusCounters)
{
    Server_Card *bear = put(players[0], "Test Bear");
    counter(players[0], bear, "-1/-1", 1);
    EXPECT_EQ(bear->getPT(), "1/1");
    EXPECT_TRUE(sbasOfKind(SbaFinding::ZeroToughness).isEmpty());
    counter(players[0], bear, "-1/-1", 3);
    EXPECT_EQ(bear->getPT(), "-1/-1");
    const QList<SbaFinding> got = sbasOfKind(SbaFinding::ZeroToughness);
    ASSERT_EQ(got.size(), 1);
    EXPECT_EQ(got[0].playerId, players[0]->getPlayerId());
    EXPECT_EQ(got[0].cardIds, (QList<int>{bear->getId()}));
    EXPECT_TRUE(got[0].reason.contains("-1"));
}

TEST_F(SbaTest, ZeroToughnessSkipsUnknownPtAndNonCreatures)
{
    Server_Card *star = put(players[0], "Test Star"); // */*: never computed
    counter(players[0], star, "-1/-1", 5);
    Server_Card *forest = put(players[0], "Forest");
    forest->setPT("0/0"); // not a creature, whatever the P/T says
    EXPECT_TRUE(sbasOfKind(SbaFinding::ZeroToughness).isEmpty());
}

TEST_F(SbaTest, UnattachedAuraUntilAttached)
{
    Server_Card *bear = put(players[1], "Test Bear");
    Server_Card *aura = put(players[0], "Test Aura");
    const QList<SbaFinding> got = sbasOfKind(SbaFinding::UnattachedAura);
    ASSERT_EQ(got.size(), 1);
    EXPECT_EQ(got[0].playerId, players[0]->getPlayerId());
    EXPECT_EQ(got[0].cardIds, (QList<int>{aura->getId()}));
    attach(players[0], aura, bear);
    EXPECT_TRUE(sbasOfKind(SbaFinding::UnattachedAura).isEmpty());
}

TEST_F(SbaTest, CurseThatEnchantsAPlayerIsNotReported)
{
    put(players[0], "Test Curse");
    EXPECT_TRUE(sbasOfKind(SbaFinding::UnattachedAura).isEmpty());
}

TEST_F(SbaTest, CounterCancellationReportsMinimumAndChangesNothing)
{
    Server_Card *bear = put(players[0], "Test Bear");
    counter(players[0], bear, "+1/+1", 3);
    EXPECT_TRUE(sbasOfKind(SbaFinding::CounterCancel).isEmpty());
    counter(players[0], bear, "-1/-1", 2);
    const QString pt = bear->getPT();
    const QMap<int, int> counters = bear->getCounters();
    const QList<SbaFinding> got = sbasOfKind(SbaFinding::CounterCancel);
    ASSERT_EQ(got.size(), 1);
    EXPECT_EQ(got[0].amount, 2);
    EXPECT_EQ(got[0].cardIds, (QList<int>{bear->getId()}));
    // Read-only: nothing on the card moved, and a second call sees the same board.
    EXPECT_EQ(bear->getPT(), pt);
    EXPECT_EQ(bear->getCounters(), counters);
    EXPECT_EQ(sbasOfKind(SbaFinding::CounterCancel), got);
}

TEST_F(SbaTest, UnnamedCountersDoNotCancel)
{
    Server_Card *bear = put(players[0], "Test Bear");
    ASSERT_TRUE(bear->setCounter(100, 2)); // plain ids from an old client have no name
    ASSERT_TRUE(bear->setCounter(101, 2));
    EXPECT_TRUE(sbasOfKind(SbaFinding::CounterCancel).isEmpty());
}

TEST_F(SbaTest, FaceDownCardsAreIgnored)
{
    Server_Card *a = put(players[0], "Test Legend");
    put(players[0], "Test Legend");
    Server_Card *aura = put(players[0], "Test Aura");
    Server_Card *bear = put(players[0], "Test Bear");
    counter(players[0], bear, "+1/+1", 1);
    counter(players[0], bear, "-1/-1", 4);
    EXPECT_EQ(sbas().size(), 4); // legend, aura, zero toughness, counters
    a->setFaceDown(true);
    aura->setFaceDown(true);
    bear->setFaceDown(true);
    EXPECT_TRUE(sbas().isEmpty());
}

TEST_F(SbaTest, TypeChangingStaticSkipsTypeChecksButNotCounters)
{
    put(players[0], "Test Legend");
    put(players[0], "Test Legend");
    put(players[0], "Test Aura");
    Server_Card *bear = put(players[0], "Test Bear");
    counter(players[0], bear, "+1/+1", 1);
    counter(players[0], bear, "-1/-1", 4);
    put(players[1], "Test Shifter");
    const QList<SbaFinding> got = sbas();
    ASSERT_EQ(got.size(), 1);
    EXPECT_EQ(got[0].kind, SbaFinding::CounterCancel);
}

TEST_F(SbaTest, OutputIsCappedWithOneMoreEntry)
{
    for (int i = 0; i < 30; ++i) {
        Server_Card *forest = put(players[i % 2], "Forest");
        ASSERT_NE(forest, nullptr);
        counter(players[i % 2], forest, "+1/+1", 1);
        counter(players[i % 2], forest, "-1/-1", 1);
    }
    const QList<SbaFinding> got = sbas();
    ASSERT_EQ(got.size(), SBA_FINDING_CAP + 1);
    for (int i = 0; i < SBA_FINDING_CAP; ++i) {
        EXPECT_EQ(got[i].kind, SbaFinding::CounterCancel);
    }
    EXPECT_EQ(got.last().kind, SbaFinding::More);
    EXPECT_EQ(got.last().amount, 5);
    EXPECT_EQ(got.last().playerId, -1);
    EXPECT_TRUE(got.last().cardIds.isEmpty());
}

TEST_F(SbaTest, ExactlyAtTheCapHasNoMoreEntry)
{
    for (int i = 0; i < SBA_FINDING_CAP; ++i) {
        Server_Card *forest = put(players[0], "Forest");
        ASSERT_NE(forest, nullptr);
        counter(players[0], forest, "+1/+1", 1);
        counter(players[0], forest, "-1/-1", 1);
    }
    const QList<SbaFinding> got = sbas();
    EXPECT_EQ(got.size(), SBA_FINDING_CAP);
    EXPECT_NE(got.last().kind, SbaFinding::More);
}

TEST_F(SbaTest, FindingsAreNotDuplicated)
{
    Server_Card *bear = put(players[0], "Test Bear");
    counter(players[0], bear, "-1/-1", 2);
    const QList<SbaFinding> got = sbas();
    // 0/0 with -1/-1 counters only: one zero-toughness finding, nothing else, however often it is asked.
    ASSERT_EQ(got.size(), 1);
    EXPECT_EQ(got[0].kind, SbaFinding::ZeroToughness);
    EXPECT_EQ(sbas(), got);
}

} // namespace
