/** @file may_play_live_limit_test.cpp
 *  @brief LIVE-LIMIT: MayPlayLimit$ 1 on a permanent's own static (not an Effect's), naming every matching card in
 *         a zone rather than a remembered/exiled set (Muldrotha, Karador), and binding X from the board for a
 *         selector that uses it (Maralen, Fae Ascendant). Made-up cards in Forge syntax.
 *  @ingroup Tests
 */

#include "game/game_config.h"
#include "game/server_card.h"
#include "game/server_cardzone.h"
#include "game/server_game.h"
#include "game/server_play_permissions.h"
#include "game/server_player.h"
#include "server_abstractuserinterface.h"
#include "server_response_containers.h"
#include "server_room.h"
#include "server_test_helpers.h"

#include <QList>
#include <QString>
#include <gtest/gtest.h>
#include <libcockatrice/deck_list/deck_list.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_next_turn.pb.h>
#include <libcockatrice/protocol/pb/game_commands.pb.h>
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
    {"bear", "Name:Test Bear\nManaCost:1\nTypes:Creature Bear\nPT:2/2\n"},
    {"giant", "Name:Test Giant\nManaCost:3\nTypes:Creature Giant\nPT:5/5\n"},
    {"karador",
     "Name:Test Karador\nManaCost:2 B\nTypes:Legendary Creature\nPT:3/4\n"
     "S:Mode$ Continuous | Affected$ Creature.nonLand+YouCtrl | Condition$ PlayerTurn | MayPlay$ True | "
     "MayPlayLimit$ 1 | EffectZone$ Battlefield | AffectedZone$ Graveyard\n"},
    {"maralen",
     "Name:Test Maralen\nManaCost:2 U\nTypes:Legendary Creature\nPT:2/3\n"
     "S:Mode$ Continuous | Affected$ Card.nonLand+cmcLEX | MayPlay$ True | MayPlayLimit$ 1 | "
     "MayPlayWithoutManaCost$ True | EffectZone$ Battlefield | AffectedZone$ Exile\n"
     "SVar:X:Count$Valid Creature.YouCtrl\n"},
};

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Bear", "Test Bear", "Test Bear", "Test Giant", "Test Karador", "Test Maralen"}) {
        deck.addCard(name, "main");
    }
    for (int i = 0; i < 12; ++i) {
        deck.addCard("Test Bear", "main");
    }
    return deck.writeToString_Native().toStdString();
}

} // namespace

class MayPlayLiveLimitTest : public ::testing::Test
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

    /// Moves the first card called @p name between zones outside any command (not a play); returns the moved card.
    Server_Card *place(Server_Player *player, const QString &name, const char *fromZone, const char *toZone)
    {
        const QList<Server_Card *> cards = zone(player, fromZone)->getCards();
        for (int index = 0; index < cards.size(); ++index) {
            Server_Card *card = cards[index];
            if (card->getName() == name) {
                const QList<Server_Card *> before = zone(player, toZone)->getCards();
                CardToMove cm;
                cm.set_card_id(QString(fromZone) == ZoneNames::DECK ? index : card->getId());
                GameEventStorage ges;
                EXPECT_EQ(player->moveCard(ges, zone(player, fromZone), {&cm}, zone(player, toZone), 0, 0),
                          Response::RespOk);
                for (Server_Card *c : zone(player, toZone)->getCards()) {
                    if (!before.contains(c)) {
                        return c;
                    }
                }
            }
        }
        ADD_FAILURE() << "no " << name.toStdString() << " in " << fromZone;
        return nullptr;
    }

    /// A manual Command_MoveCard through the command path, as a client sends it: spends a listed permission.
    Response::ResponseCode play(Server_Player *player, const char *fromZone, Server_Card *card)
    {
        GameCommand command;
        auto *move = command.MutableExtension(Command_MoveCard::ext);
        move->set_start_player_id(player->getPlayerId());
        move->set_start_zone(fromZone);
        move->set_target_player_id(player->getPlayerId());
        move->set_target_zone(ZoneNames::TABLE);
        move->set_x(0);
        move->set_y(0);
        move->mutable_cards_to_move()->add_card()->set_card_id(card->getId());
        GameEventStorage ges;
        const auto response = player->processGameCommand(command, rc, ges);
        ges.sendToGame(game);
        return response;
    }

    Response::ResponseCode nextTurn(Server_Player *player)
    {
        GameCommand command;
        command.MutableExtension(Command_NextTurn::ext);
        GameEventStorage ges;
        const auto response = player->processGameCommand(command, rc, ges);
        ges.sendToGame(game);
        return response;
    }

    QList<serverrules::PlayPermission> permissions(int playerId)
    {
        return serverrules::playPermissionsOf(game, server.library, playerId);
    }

    Server_Player *activePlayer()
    {
        return players[game->getActivePlayer()];
    }
};

// Karador's shape: a card's own static naming every matching card in a zone (not a remembered/exiled set).
TEST_F(MayPlayLiveLimitTest, OneGraveyardCardPerTurnIsOfferedAndSpendingOneHidesTheOthers)
{
    startGame();
    Server_Player *p = activePlayer();
    const int id = p->getPlayerId();
    place(p, "Test Karador", ZoneNames::DECK, ZoneNames::TABLE);
    Server_Card *bear1 = place(p, "Test Bear", ZoneNames::DECK, ZoneNames::GRAVE);
    Server_Card *bear2 = place(p, "Test Bear", ZoneNames::DECK, ZoneNames::GRAVE);

    auto perms = permissions(id);
    ASSERT_EQ(perms.size(), 2) << "both graveyard creatures should be offered";
    EXPECT_EQ(perms[0].limitGroup, perms[1].limitGroup);
    EXPECT_GT(perms[0].limitGroup, 0);
    EXPECT_EQ(perms[0].duration, serverrules::PlayDuration::ThisTurn);

    // Playing one spends the whole group: the other disappears too, for the rest of the turn.
    EXPECT_EQ(play(p, ZoneNames::GRAVE, bear1), Response::RespOk);
    EXPECT_TRUE(permissions(id).isEmpty());

    // The opponent's turn, then back to this player's turn: the limit resets.
    ASSERT_EQ(nextTurn(p), Response::RespOk);
    ASSERT_EQ(nextTurn(players[1 - id]), Response::RespOk);
    perms = permissions(id);
    ASSERT_EQ(perms.size(), 1);
    EXPECT_EQ(perms[0].cardId, bear2->getId());
}

// Not the active player's turn: Condition$ PlayerTurn keeps the permission off.
TEST_F(MayPlayLiveLimitTest, ConditionPlayerTurnGatesTheLimitedStatic)
{
    startGame();
    Server_Player *p = activePlayer();
    Server_Player *other = players[1 - p->getPlayerId()];
    place(p, "Test Karador", ZoneNames::DECK, ZoneNames::TABLE);
    place(p, "Test Bear", ZoneNames::DECK, ZoneNames::GRAVE);
    EXPECT_EQ(permissions(p->getPlayerId()).size(), 1);

    ASSERT_EQ(nextTurn(p), Response::RespOk); // now the opponent's turn
    EXPECT_TRUE(permissions(p->getPlayerId()).isEmpty());
    EXPECT_TRUE(permissions(other->getPlayerId()).isEmpty()); // Karador's controller is still p, not the opponent
}

// Maralen's shape: X in the selector (cmcLEX) is bound from the board each time, and still shares one live-limit
// group across every card it ends up matching.
TEST_F(MayPlayLiveLimitTest, XIsBoundFromTheBoardAndTheGroupIsStillShared)
{
    startGame();
    Server_Player *p = activePlayer();
    const int id = p->getPlayerId();
    place(p, "Test Maralen", ZoneNames::DECK, ZoneNames::TABLE); // one creature YouCtrl: X == 1
    Server_Card *cheapInExile = place(p, "Test Bear", ZoneNames::DECK, ZoneNames::EXILE);  // cmc 1
    Server_Card *costlyInExile = place(p, "Test Giant", ZoneNames::DECK, ZoneNames::EXILE); // cmc 3

    auto perms = permissions(id);
    ASSERT_EQ(perms.size(), 1) << "only the cmc-1 card is at or under X == 1";
    EXPECT_EQ(perms[0].cardId, cheapInExile->getId());

    // Two more creatures YouCtrl raise X to 3: the board is re-read live, with no new static line.
    place(p, "Test Bear", ZoneNames::DECK, ZoneNames::TABLE);
    place(p, "Test Bear", ZoneNames::DECK, ZoneNames::TABLE);
    perms = permissions(id);
    ASSERT_EQ(perms.size(), 2) << "X now covers the cmc-3 card too";

    // Still one live-limit group: playing the cmc-1 card spends the permission on the cmc-3 one as well.
    EXPECT_EQ(play(p, ZoneNames::EXILE, cheapInExile), Response::RespOk);
    EXPECT_TRUE(permissions(id).isEmpty());
    EXPECT_NE(costlyInExile, nullptr);
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
