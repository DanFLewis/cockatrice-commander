/** @file server_public_submissions_test.cpp
 *  @brief Tests that pre-auth sessions allow LIST_SUBMISSIONS while still requiring login for writes.
 *  @ingroup Tests
 */

#include "libcockatrice/protocol/pb/response.pb.h"
#include "libcockatrice/protocol/pb/server_message.pb.h"
#include "libcockatrice/server/dev/servatrice_in_memory_database_interface.h"
#include "server.h"
#include "server_protocolhandler.h"

#include <QString>
#include <gtest/gtest.h>
#include <libcockatrice/protocol/pb/command_list_submissions.pb.h>
#include <libcockatrice/protocol/pb/command_submit_issue_report.pb.h>
#include <libcockatrice/protocol/pb/command_submit_priority_deck.pb.h>
#include <libcockatrice/protocol/pb/commands.pb.h>
#include <libcockatrice/protocol/pb/response_list_submissions.pb.h>
#include <libcockatrice/protocol/pb/session_commands.pb.h>
#include <libcockatrice/rng/rng_abstract.h>

RNG_Abstract *rng = nullptr; // referenced by the server_remote library

namespace
{

class FakeServer : public Server
{
public:
    FakeServer()
    {
        setDatabaseInterface(new Servatrice_InMemoryDatabaseInterface());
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
        return QStringLiteral("127.0.0.1");
    }
    QString getConnectionType() const override
    {
        return {};
    }

    Response::ResponseCode lastResponseCode = Response::RespNothing;
    int lastExtendedSessionCommand = -1;
    std::string lastAfterCursor;

protected:
    Response::ResponseCode
    processExtendedSessionCommand(int cmdType, const SessionCommand &cmd, ResponseContainer & /*rc*/) override
    {
        lastExtendedSessionCommand = cmdType;
        if (cmd.HasExtension(Command_ListSubmissions::ext)) {
            const auto &listCmd = cmd.GetExtension(Command_ListSubmissions::ext);
            lastAfterCursor = listCmd.has_after() ? listCmd.after() : "";
        }
        return Response::RespOk;
    }

    void transmitProtocolItem(const ServerMessage &item) override
    {
        if (item.message_type() == ServerMessage::RESPONSE) {
            lastResponseCode = item.response().response_code();
        }
    }
};

class PreAuthSubmissionsTest : public ::testing::Test
{
protected:
    FakeServer server;
    TestHandler handler{&server, server.getDatabaseInterface()};
};

TEST_F(PreAuthSubmissionsTest, ListSubmissionsAllowedBeforeLogin)
{
    CommandContainer cont;
    cont.set_cmd_id(1);
    cont.add_session_command()->MutableExtension(Command_ListSubmissions::ext);

    handler.processCommandContainer(cont);
    EXPECT_EQ(handler.lastExtendedSessionCommand, static_cast<int>(SessionCommand::LIST_SUBMISSIONS));
    EXPECT_EQ(handler.lastResponseCode, Response::RespOk);
}

TEST_F(PreAuthSubmissionsTest, ListSubmissionsWithCursorAllowedBeforeLogin)
{
    CommandContainer cont;
    cont.set_cmd_id(4);
    auto *cmd = cont.add_session_command()->MutableExtension(Command_ListSubmissions::ext);
    cmd->set_after("1796000000:deck-20261206T120000Z-1a2b3c4d");

    handler.processCommandContainer(cont);
    EXPECT_EQ(handler.lastExtendedSessionCommand, static_cast<int>(SessionCommand::LIST_SUBMISSIONS));
    EXPECT_EQ(handler.lastAfterCursor, "1796000000:deck-20261206T120000Z-1a2b3c4d");
    EXPECT_EQ(handler.lastResponseCode, Response::RespOk);

    Response_ListSubmissions resp;
    resp.set_next_cursor("1796000000:deck-20261206T120000Z-1a2b3c4d");
    resp.add_items()->set_cursor("1796000000:deck-20261206T120000Z-1a2b3c4d");
    EXPECT_EQ(resp.next_cursor(), "1796000000:deck-20261206T120000Z-1a2b3c4d");
    EXPECT_EQ(resp.items(0).cursor(), "1796000000:deck-20261206T120000Z-1a2b3c4d");
}

TEST_F(PreAuthSubmissionsTest, MutatingSubmissionCommandsStillRequireLogin)
{
    {
        CommandContainer cont;
        cont.set_cmd_id(2);
        auto *cmd = cont.add_session_command()->MutableExtension(Command_SubmitPriorityDeck::ext);
        cmd->set_deck_name("Test");
        handler.processCommandContainer(cont);
        EXPECT_EQ(handler.lastExtendedSessionCommand, -1);
        EXPECT_EQ(handler.lastResponseCode, Response::RespLoginNeeded);
    }
    {
        CommandContainer cont;
        cont.set_cmd_id(3);
        auto *cmd = cont.add_session_command()->MutableExtension(Command_SubmitIssueReport::ext);
        cmd->set_title("Bug");
        handler.processCommandContainer(cont);
        EXPECT_EQ(handler.lastExtendedSessionCommand, -1);
        EXPECT_EQ(handler.lastResponseCode, Response::RespLoginNeeded);
    }
}

} // namespace
