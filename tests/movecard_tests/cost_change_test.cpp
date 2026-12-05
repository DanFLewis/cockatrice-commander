/** @file cost_change_test.cpp
 *  @brief COST-S1: ReduceCost / RaiseCost statics priced by the server in PayCost: counted amounts ("for each
 *         ..."), activated-ability costs, and the shapes it can't read staying manual with a veto.
 *  @ingroup Tests
 */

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

#include <QList>
#include <QString>
#include <gtest/gtest.h>
#include <libcockatrice/deck_list/deck_list.h>
#include <libcockatrice/protocol/pb/command_activate_ability.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_pay_cost.pb.h>
#include <libcockatrice/protocol/pb/command_undo_mana.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/game_commands.pb.h>
#include <libcockatrice/protocol/pb/game_event_container.pb.h>
#include <libcockatrice/protocol/pb/response.pb.h>
#include <libcockatrice/protocol/pb/response_pay_cost.pb.h>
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
    {"forest", "Name:Forest\nTypes:Basic Land Forest\n"},
    {"charm", "Name:Test Charm\nManaCost:2 W\nTypes:Instant\nA:SP$ Draw | NumCards$ 1\n"},
    {"bear", "Name:Test Bear\nManaCost:1 G\nTypes:Creature Bear\nPT:2/2\n"},
    {"crowd", "Name:Test Crowd\nManaCost:3\nTypes:Artifact\n"
              "S:Mode$ ReduceCost | ValidCard$ Instant | Type$ Spell | Activator$ You | Amount$ X\n"
              "SVar:X:Count$Valid Creature.YouCtrl\n"},
    {"pricey", "Name:Test Pricey\nManaCost:3\nTypes:Artifact\n"
               "S:Mode$ ReduceCost | ValidCard$ Instant | Type$ Spell | Activator$ You | Amount$ X\n"
               "SVar:X:Count$xPaid\n"},
    {"tool", "Name:Test Tool\nManaCost:1\nTypes:Artifact\n"
             "S:Mode$ ReduceCost | ValidCard$ Artifact | Type$ Ability | Activator$ You | Amount$ 1\n"
             "A:AB$ Draw | Cost$ 2 | NumCards$ 1\n"},
    {"hag", "Name:Test Hag\nManaCost:1\nTypes:Artifact\n"
            "S:Mode$ ReduceCost | ValidCard$ Instant | Type$ Spell | Activator$ Hexed | Amount$ 1\n"},
};

std::string makeDeck(bool withBanner)
{
    DeckList deck;
    if (withBanner) {
        deck.setBannerCard(CardRef{"Test Leader"});
    }
    for (const char *name : {"Test Charm", "Test Bear", "Test Crowd", "Test Pricey", "Test Tool", "Test Hag"}) {
        for (int i = 0; i < 4; ++i) {
            deck.addCard(name, "main");
        }
    }
    for (int i = 0; i < 10; ++i) {
        deck.addCard("Forest", "main");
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

struct Paid
{
    Response::ResponseCode code = Response::RespInternalError;
    Response_PayCost response;
    bool hasResponse = false;

    [[nodiscard]] bool hasIssueContaining(const char *text) const
    {
        for (const std::string &issue : response.issues()) {
            if (QString::fromStdString(issue).contains(QLatin1String(text))) {
                return true;
            }
        }
        return false;
    }
};

struct Pay
{
    bool preview = false;
    bool hasPayment = false;
    int w = 0, u = 0, b = 0, r = 0, g = 0, c = 0;
    QList<int> sources;          ///< card ids to tap (ability 0)
    QList<QString> sourceChoice; ///< one choice per source, empty for none
};

class CostChangeTest : public ::testing::Test
{
protected:
    LowestRng testRng;
    ScriptedServer server;
    Server_Room room{0, 0, "", "", "", "", false, "", {}, &server};
    ServerInfo_User users[2];
    QuietUserInterface *uis[2] = {};
    Server_Game *game = nullptr;
    Server_Player *players[2] = {};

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

    void startGame(bool commander = false, bool automate = true)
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
                          .commanderRules = commander,
                          .automateCardEffects = automate};
        game = new Server_Game(config, &room);
        ResponseContainer rc(0);
        for (auto *ui : uis) {
            game->addPlayer(ui, rc, GameRoleInfo{}, false);
        }
        const auto all = game->getPlayers();
        for (int i = 0; i < 2; ++i) {
            players[i] = qobject_cast<Server_Player *>(all.value(i));
            ASSERT_NE(players[i], nullptr);
            Command_DeckSelect cmd;
            cmd.set_deck(makeDeck(commander));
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

    /// Moves the first card called @p name from hand or library to @p to and returns it.
    static Server_Card *put(Server_Player *player, const QString &name, const char *to = ZoneNames::TABLE)
    {
        for (const char *from : {ZoneNames::HAND, ZoneNames::DECK}) {
            const QList<Server_Card *> cards = zone(player, from)->getCards();
            for (int i = 0; i < cards.size(); ++i) {
                if (cards[i]->getName() == name) {
                    const QList<Server_Card *> before = zone(player, to)->getCards();
                    CardToMove move;
                    move.set_card_id(qstrcmp(from, ZoneNames::DECK) == 0 ? i : cards[i]->getId());
                    GameEventStorage ges;
                    EXPECT_EQ(player->moveCard(ges, zone(player, from), {&move}, zone(player, to), 0, 0),
                              Response::RespOk);
                    for (Server_Card *moved : zone(player, to)->getCards()) {
                        if (!before.contains(moved)) {
                            return moved;
                        }
                    }
                }
            }
        }
        ADD_FAILURE() << "no " << name.toStdString();
        return nullptr;
    }

    static void move(Server_Player *player, Server_Card *card, const char *from, const char *to)
    {
        CardToMove cardToMove;
        cardToMove.set_card_id(card->getId());
        GameEventStorage ges;
        ASSERT_EQ(player->moveCard(ges, zone(player, from), {&cardToMove}, zone(player, to), 0, 0), Response::RespOk);
    }

    static Server_Counter *counter(Server_Player *player, const QString &name)
    {
        for (Server_Counter *c : player->getCounters()) {
            if (c->getName() == name) {
                return c;
            }
        }
        return nullptr;
    }

    static int pool(Server_Player *player, const QString &name)
    {
        const Server_Counter *c = counter(player, name);
        return c ? c->getCount() : -1;
    }

    static void setPool(Server_Player *player, const QString &name, int value)
    {
        Server_Counter *c = counter(player, name);
        ASSERT_NE(c, nullptr);
        ASSERT_TRUE(c->setCount(value) || c->getCount() == value);
    }

    static Paid pay(Server_Player *player, const Server_Card *spell, GameEventStorage &ges, const Pay &p = {})
    {
        Command_PayCost cmd;
        cmd.set_card_id(spell ? spell->getId() : 12345);
        cmd.set_preview(p.preview);
        if (p.hasPayment) {
            auto *m = cmd.mutable_payment();
            m->set_w(p.w);
            m->set_u(p.u);
            m->set_b(p.b);
            m->set_r(p.r);
            m->set_g(p.g);
            m->set_c(p.c);
        }
        for (int i = 0; i < p.sources.size(); ++i) {
            auto *source = cmd.add_sources();
            source->set_card_id(p.sources[i]);
            if (!p.sourceChoice.value(i).isEmpty()) {
                source->add_choice(p.sourceChoice[i].toStdString());
            }
        }
        ResponseContainer rc(0);
        Paid result;
        result.code = player->cmdPayCost(cmd, rc, ges);
        if (auto *re = dynamic_cast<Response_PayCost *>(rc.getResponseExtension())) {
            result.response = *re;
            result.hasResponse = true;
        }
        return result;
    }

    static Response::ResponseCode undoMana(Server_Player *player, GameEventStorage &ges)
    {
        Command_UndoMana cmd;
        ResponseContainer rc(0);
        return player->cmdUndoMana(cmd, rc, ges);
    }
};

TEST_F(CostChangeTest, CountedReductionIsCountedWhenPriced)
{
    startGame();
    Server_Player *p = players[0];
    put(p, "Test Crowd");
    put(p, "Test Bear");
    put(p, "Test Bear");
    Server_Card *charm = put(p, "Test Charm", ZoneNames::STACK);
    GameEventStorage preview;
    Paid planned = pay(p, charm, preview, Pay{.preview = true});
    ASSERT_EQ(planned.code, Response::RespOk);
    EXPECT_EQ(planned.response.cost(), "W");
    EXPECT_EQ(planned.response.base_cost(), "2 W");
    ASSERT_EQ(planned.response.adjustments_size(), 1);
    EXPECT_FALSE(planned.hasIssueContaining("may be changed"));
}

TEST_F(CostChangeTest, ReductionNeverGoesBelowTheGenericPart)
{
    startGame();
    Server_Player *p = players[0];
    put(p, "Test Crowd");
    for (int i = 0; i < 4; ++i) {
        put(p, "Test Bear");
    }
    Server_Card *charm = put(p, "Test Charm", ZoneNames::STACK);
    GameEventStorage preview;
    Paid planned = pay(p, charm, preview, Pay{.preview = true});
    ASSERT_EQ(planned.code, Response::RespOk);
    EXPECT_EQ(planned.response.cost(), "W");
}

TEST_F(CostChangeTest, ACountTheServerCannotKnowVetoesAutoPay)
{
    startGame();
    Server_Player *p = players[0];
    put(p, "Test Pricey"); // Count$xPaid: no X was paid for a spell
    Server_Card *charm = put(p, "Test Charm", ZoneNames::STACK);
    GameEventStorage preview;
    Paid planned = pay(p, charm, preview, Pay{.preview = true});
    ASSERT_EQ(planned.code, Response::RespOk);
    EXPECT_TRUE(planned.hasIssueContaining("Test Pricey"));
}

TEST_F(CostChangeTest, AnUnreadableActivatorVetoesAutoPay)
{
    startGame();
    Server_Player *p = players[0];
    put(p, "Test Hag");
    Server_Card *charm = put(p, "Test Charm", ZoneNames::STACK);
    GameEventStorage preview;
    Paid planned = pay(p, charm, preview, Pay{.preview = true});
    ASSERT_EQ(planned.code, Response::RespOk);
    EXPECT_TRUE(planned.hasIssueContaining("Test Hag"));
}

TEST_F(CostChangeTest, AbilityCostReducedByAStaticThatNamesAbilities)
{
    startGame();
    Server_Player *p = players[0];
    Server_Card *tool = put(p, "Test Tool");
    Command_ActivateAbility act;
    act.set_card_id(tool->getId());
    act.set_ability_index(0);
    ResponseContainer rc(0);
    GameEventStorage ges;
    ASSERT_EQ(p->cmdActivateAbility(act, rc, ges), Response::RespOk);
    const QList<Server_Card *> stack = zone(p, ZoneNames::STACK)->getCards();
    ASSERT_FALSE(stack.isEmpty());
    GameEventStorage preview;
    Paid planned = pay(p, stack.last(), preview, Pay{.preview = true});
    ASSERT_EQ(planned.code, Response::RespOk);
    EXPECT_FALSE(planned.hasIssueContaining("may be changed"));
    EXPECT_EQ(planned.response.cost(), "1");
    EXPECT_EQ(planned.response.base_cost(), "2");
    EXPECT_GE(planned.response.adjustments_size(), 1);
}

TEST_F(CostChangeTest, SpellStaticsDoNotPriceAbilities)
{
    startGame();
    Server_Player *p = players[0];
    put(p, "Test Crowd"); // Type$ Spell only
    Server_Card *tool = put(p, "Test Tool");
    Command_ActivateAbility act;
    act.set_card_id(tool->getId());
    act.set_ability_index(0);
    ResponseContainer rc(0);
    GameEventStorage ges;
    ASSERT_EQ(p->cmdActivateAbility(act, rc, ges), Response::RespOk);
    const QList<Server_Card *> stack = zone(p, ZoneNames::STACK)->getCards();
    GameEventStorage preview;
    Paid planned = pay(p, stack.last(), preview, Pay{.preview = true});
    ASSERT_EQ(planned.code, Response::RespOk);
    EXPECT_FALSE(planned.hasIssueContaining("Test Crowd"));
}

} // namespace
