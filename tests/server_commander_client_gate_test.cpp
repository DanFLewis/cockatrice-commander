/** @file server_commander_client_gate_test.cpp
 *  @brief Tests that commander-rules games are closed to clients that do not advertise "commander_rules_v1".
 *  @ingroup Tests
 */

#include "libcockatrice/protocol/pb/response.pb.h"
#include "libcockatrice/protocol/pb/server_message.pb.h"
#include "libcockatrice/server/dev/servatrice_in_memory_database_interface.h"
#include "server.h"
#include "server_protocolhandler.h"
#include "server_room.h"

#include <QString>
#include <gtest/gtest.h>
#include <libcockatrice/protocol/pb/commands.pb.h>
#include <libcockatrice/protocol/pb/room_commands.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_user.pb.h>
#include <libcockatrice/protocol/pb/session_commands.pb.h>
#include <libcockatrice/rng/rng_abstract.h>
#include <string>

RNG_Abstract *rng = nullptr; // referenced by the server_remote library

namespace
{

class FakeServer : public Server
{
public:
    explicit FakeServer(Server_DatabaseInterface *db)
    {
        setDatabaseInterface(db);
    }
    void insertRoom(Server_Room *newRoom)
    {
        addRoom(newRoom);
    }
};

class TestHandler : public Server_ProtocolHandler
{
public:
    TestHandler(Server *_server, Server_DatabaseInterface *_db) : Server_ProtocolHandler(_server, _db)
    {
    }

    QString getAddress() const override
    {
        return {};
    }
    QString getConnectionType() const override
    {
        return {};
    }

    Response::ResponseCode lastResponseCode = Response::RespNothing;
    int serverMessages = 0;
    std::string lastServerMessage;

protected:
    void transmitProtocolItem(const ServerMessage &item) override
    {
        if (item.message_type() == ServerMessage::RESPONSE) {
            lastResponseCode = item.response().response_code();
        } else if (item.message_type() == ServerMessage::SESSION_EVENT) {
            ++serverMessages;
        }
    }
};

class CommanderClientGateTest : public ::testing::Test
{
protected:
    Servatrice_InMemoryDatabaseInterface db;
    FakeServer server{&db};
    Server_Room *room = nullptr;
    int nextCmdId = 1;
    int nextUserId = 1;
    TestHandler host{&server, &db};
    TestHandler withFeature{&server, &db};
    TestHandler withoutFeature{&server, &db};

    void SetUp() override
    {
        for (const char *name : {"new", "old", "host"}) {
            ServerInfo_User user;
            user.set_name(name);
            user.set_user_level(ServerInfo_User::IsUser | ServerInfo_User::IsRegistered);
            user.set_id(nextUserId++);
            db.addUser(user);
        }
        db.setAuthenticationResult(PasswordRight);
        room = new Server_Room(1, 1000, "test room", "", "", "", false, "Welcome", QStringList(), &server);
        server.insertRoom(room);
    }

    void TearDown() override
    {
        // Drop the games (and their players) while the handlers are still alive.
        delete room;
        room = nullptr;
    }

    Response::ResponseCode send(TestHandler &h, const CommandContainer &cont)
    {
        h.processCommandContainer(cont);
        return h.lastResponseCode;
    }

    void login(TestHandler &h, const char *name, bool withFeature)
    {
        CommandContainer cont;
        cont.set_cmd_id(nextCmdId++);
        Command_Login cmd;
        cmd.set_user_name(name);
        if (withFeature) {
            cmd.add_clientfeatures(COMMANDER_RULES_CLIENT_FEATURE);
        }
        cont.add_session_command()->MutableExtension(Command_Login::ext)->CopyFrom(cmd);
        ASSERT_EQ(send(h, cont), Response::RespOk);

        CommandContainer joinRoom;
        joinRoom.set_cmd_id(nextCmdId++);
        Command_JoinRoom jr;
        jr.set_room_id(1);
        joinRoom.add_session_command()->MutableExtension(Command_JoinRoom::ext)->CopyFrom(jr);
        ASSERT_EQ(send(h, joinRoom), Response::RespOk);
    }

    Response::ResponseCode createGame(TestHandler &h, bool commander, bool spectator = false)
    {
        CommandContainer cont;
        cont.set_cmd_id(nextCmdId++);
        cont.set_room_id(1);
        Command_CreateGame cmd;
        cmd.set_description("g");
        cmd.set_max_players(4);
        cmd.set_spectators_allowed(true);
        cmd.set_join_as_spectator(spectator);
        cmd.set_commander_rules(commander);
        cont.add_room_command()->MutableExtension(Command_CreateGame::ext)->CopyFrom(cmd);
        return send(h, cont);
    }

    Response::ResponseCode joinGame(TestHandler &h, int gameId, bool spectator, bool judge = false)
    {
        CommandContainer cont;
        cont.set_cmd_id(nextCmdId++);
        cont.set_room_id(1);
        Command_JoinGame cmd;
        cmd.set_game_id(gameId);
        cmd.set_spectator(spectator);
        cmd.set_join_as_judge(judge);
        cont.add_room_command()->MutableExtension(Command_JoinGame::ext)->CopyFrom(cmd);
        return send(h, cont);
    }

    int lastGameId() const
    {
        int maxId = -1;
        for (auto it = room->getGames().constBegin(); it != room->getGames().constEnd(); ++it) {
            maxId = qMax(maxId, it.key());
        }
        return maxId;
    }
};

TEST_F(CommanderClientGateTest, CreateWithFeatureSucceedsWithoutIsRefused)
{
    login(withFeature, "new", true);
    login(withoutFeature, "old", false);

    EXPECT_EQ(createGame(withFeature, true), Response::RespOk);
    const int before = withoutFeature.serverMessages;
    EXPECT_EQ(createGame(withoutFeature, true), Response::RespClientUpdateRequired);
    EXPECT_EQ(withoutFeature.serverMessages, before + 1); // the reason string
    // a non-commander game stays open to a client without the feature
    EXPECT_EQ(createGame(withoutFeature, false), Response::RespOk);
}

TEST_F(CommanderClientGateTest, JoinCommanderGameAsPlayerSpectatorAndJudge)
{
    login(host, "host", true);
    login(withFeature, "new", true);
    login(withoutFeature, "old", false);

    ASSERT_EQ(createGame(host, true), Response::RespOk);
    const int gameId = lastGameId();
    ASSERT_GE(gameId, 0);

    EXPECT_EQ(joinGame(withoutFeature, gameId, false), Response::RespClientUpdateRequired);
    EXPECT_EQ(joinGame(withoutFeature, gameId, true), Response::RespClientUpdateRequired);
    EXPECT_EQ(joinGame(withoutFeature, gameId, true, true), Response::RespClientUpdateRequired);
    EXPECT_EQ(joinGame(withFeature, gameId, false), Response::RespOk);
}

TEST_F(CommanderClientGateTest, NonCommanderGameIsOpenToEveryClient)
{
    login(host, "host", false);
    login(withoutFeature, "old", false);

    ASSERT_EQ(createGame(host, false), Response::RespOk);
    EXPECT_EQ(joinGame(withoutFeature, lastGameId(), false), Response::RespOk);
}

} // namespace
