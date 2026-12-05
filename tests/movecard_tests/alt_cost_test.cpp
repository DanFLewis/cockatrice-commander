/** @file alt_cost_test.cpp
 *  @brief Tests for ALT-COST: the payer says in Command_PayCost (alt_cost) that a spell is cast for its
 *         `Mode$ AlternativeCost` static; CostPayer checks the condition, then charges that cost instead of the mana cost.
 *         The commander-gated free spells are read from real Forge scripts (FORGE_CARDSFOLDER; skipped when unset).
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

#include <QFile>
#include <QList>
#include <QProcessEnvironment>
#include <QString>
#include <gtest/gtest.h>
#include <libcockatrice/deck_list/deck_list.h>
#include <libcockatrice/protocol/pb/command_activate_ability.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_resolve_card.pb.h>
#include <libcockatrice/protocol/pb/command_undo_resolve.pb.h>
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
    {"bear", "Name:Test Bear\nManaCost:1 G\nTypes:Creature Bear\nPT:2/2\n"},
    {"life", "Name:Test Life\nManaCost:2 G\nTypes:Instant\nS:Mode$ AlternativeCost | ValidSA$ Spell.Self | EffectZone$ All | Cost$ PayLife<3> | IsPresent$ Forest.YouCtrl\nA:SP$ Draw | NumCards$ 1\n"},
    {"night", "Name:Test Night\nManaCost:2 U\nTypes:Instant\nS:Mode$ AlternativeCost | ValidSA$ Spell.Self | EffectZone$ All | Cost$ 0 | Condition$ NotPlayerTurn\nA:SP$ Draw | NumCards$ 1\n"},
    {"oddly", "Name:Test Odd\nManaCost:2 U\nTypes:Instant\nS:Mode$ AlternativeCost | ValidSA$ Spell.Self | EffectZone$ All | Cost$ 0 | ManaRestriction$ Treasure\nA:SP$ Draw | NumCards$ 1\n"},
    {"kick", "Name:Test Kick\nManaCost:2 G\nTypes:Instant\nK:Kicker:1\nS:Mode$ AlternativeCost | ValidSA$ Spell.Self | EffectZone$ All | Cost$ G\nA:SP$ Draw | NumCards$ 1\n"},
};

/// The real script of @p file ("f/fierce_guardianship.txt"), or an empty string.
QString realScript(const QString &file)
{
    const QString folder = QProcessEnvironment::systemEnvironment().value("FORGE_CARDSFOLDER");
    QFile f(folder + "/" + file);
    return !folder.isEmpty() && f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

const char *kRealScripts[][2] = {
    {"f/fierce_guardianship.txt", "fierce"},
    {"d/deadly_rollick.txt", "rollick"},
    {"f/force_of_negation.txt", "negation"},
    {"i/invigorate.txt", "invigorate"},
};

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Bear", "Test Life", "Test Night", "Test Odd", "Test Kick", "Fierce Guardianship", "Deadly Rollick", "Force of Negation", "Invigorate"}) {
        deck.addCard(name, "main");
    }
    for (int i = 0; i < 30; ++i) {
        deck.addCard("Forest", "main");
    }
    return deck.writeToString_Native().toStdString();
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
    int kicks = -1; ///< times kicked; negative sends none
    bool alt = false;
    bool buyback = false;
    bool hasPayment = false;
    int w = 0, u = 0, b = 0, r = 0, g = 0, c = 0;
    QList<int> sources;          ///< card ids to tap (ability 0)
    QList<QString> sourceChoice; ///< one choice per source, empty for none
};

class AltCostTest : public ::testing::Test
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
        for (const auto &[file, name] : kRealScripts) {
            const QString text = realScript(file);
            if (!text.isEmpty()) {
                server.library.addScript(name, text);
            }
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
        if (p.kicks >= 0) {
            cmd.set_kicks(p.kicks);
        }
        if (p.buyback) {
            cmd.set_buyback(true);
        }
        if (p.alt) {
            cmd.set_alt_cost(true);
        }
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

    static Response::ResponseCode resolve(Server_Player *player, Server_Card *card, GameEventStorage &ges)
    {
        Command_ResolveCard cmd;
        cmd.set_card_id(card ? card->getId() : 12345);
        ResponseContainer rc(0);
        return player->cmdResolveCard(cmd, rc, ges);
    }

    static Response::ResponseCode undoResolve(Server_Player *player, GameEventStorage &ges)
    {
        Command_UndoResolve cmd;
        ResponseContainer rc(0);
        return player->cmdUndoResolve(cmd, rc, ges);
    }

    static int handSize(Server_Player *player)
    {
        return zone(player, ZoneNames::HAND)->getCards().size();
    }
};

#define NEED_SCRIPTS()                                                                                                 \
    if (realScript("f/fierce_guardianship.txt").isEmpty()) {                                                          \
        GTEST_SKIP() << "FORGE_CARDSFOLDER not set";                                                                   \
    }

/// Casts @p name onto the stack and returns the spell.
#define CAST(spell, name, p) Server_Card *spell = put(p, name, ZoneNames::STACK); ASSERT_NE(spell, nullptr)

TEST_F(AltCostTest, FreeSpellWithACommanderIsPaidWithNothingAndRecordsNoMana)
{
    NEED_SCRIPTS();
    startGame(true);
    Server_Player *p = players[0];
    Server_Card *bear = put(p, "Test Bear");
    ASSERT_NE(bear, nullptr);
    bear->setCommander(true);
    CAST(spell, "Fierce Guardianship", p);
    GameEventStorage previewEvents;
    Paid preview = pay(p, spell, previewEvents, Pay{.preview = true, .alt = true});
    ASSERT_EQ(preview.code, Response::RespOk);
    EXPECT_EQ(preview.response.cost(), "0");
    EXPECT_TRUE(preview.response.alt_cost_paid());
    GameEventStorage ges;
    Paid paid = pay(p, spell, ges, Pay{.alt = true});
    EXPECT_EQ(paid.code, Response::RespOk);
    EXPECT_TRUE(paid.response.paid()) << "status " << paid.response.status();
    EXPECT_TRUE(paid.response.alt_cost_paid());
    EXPECT_EQ(undoMana(p, ges), Response::RespOk);
}

TEST_F(AltCostTest, WithoutTheFieldTheFullManaCostIsPriced)
{
    NEED_SCRIPTS();
    startGame(true);
    Server_Player *p = players[0];
    Server_Card *bear = put(p, "Test Bear");
    bear->setCommander(true);
    CAST(spell, "Fierce Guardianship", p);
    GameEventStorage ges;
    Paid preview = pay(p, spell, ges, Pay{.preview = true});
    EXPECT_EQ(preview.response.cost(), "2 U");
    EXPECT_FALSE(preview.response.alt_cost_paid());
}

TEST_F(AltCostTest, RefusedWhenTheCommanderIsNotOnTheBattlefield)
{
    NEED_SCRIPTS();
    startGame(true);
    Server_Player *p = players[0];
    put(p, "Test Bear"); // not a commander
    CAST(spell, "Deadly Rollick", p);
    GameEventStorage ges;
    Paid paid = pay(p, spell, ges, Pay{.alt = true});
    EXPECT_EQ(paid.code, Response::RespContextError);
    EXPECT_FALSE(paid.response.paid());
    EXPECT_TRUE(paid.hasIssueContaining("condition isn't met"));
    EXPECT_EQ(undoMana(p, ges), Response::RespContextError) << "nothing was recorded";
}

TEST_F(AltCostTest, CostsThatNeedACardPickStayManualWithAReason)
{
    NEED_SCRIPTS();
    startGame(true);
    Server_Player *p = players[1];
    CAST(negation, "Force of Negation", p);
    GameEventStorage ges;
    Paid a = pay(p, negation, ges, Pay{.alt = true});
    EXPECT_FALSE(a.response.paid());
    EXPECT_TRUE(a.hasIssueContaining("alt-cost:unreadable")) << "ExileFromHand is not charged by the server";
    CAST(invigorate, "Invigorate", p);
    Paid b = pay(p, invigorate, ges, Pay{.alt = true});
    EXPECT_FALSE(b.response.paid());
    EXPECT_TRUE(b.hasIssueContaining("alt-cost:unreadable"));
}

TEST_F(AltCostTest, LifeCostIsPaidAndUndone)
{
    startGame();
    Server_Player *p = players[0];
    put(p, "Forest");
    CAST(spell, "Test Life", p);
    const int life = p->getLifeTotal();
    GameEventStorage ges;
    Paid paid = pay(p, spell, ges, Pay{.alt = true});
    ASSERT_TRUE(paid.response.paid()) << paid.response.DebugString();
    EXPECT_EQ(p->getLifeTotal(), life - 3);
    EXPECT_EQ(undoMana(p, ges), Response::RespOk);
    EXPECT_EQ(p->getLifeTotal(), life);
}

TEST_F(AltCostTest, ConditionNamedByTheTurnIsRead)
{
    startGame();
    Server_Player *active = players[0];
    Server_Player *other = players[1];
    ASSERT_EQ(game->getActivePlayer(), active->getPlayerId());
    CAST(onTurn, "Test Night", active);
    GameEventStorage ges;
    Paid refused = pay(active, onTurn, ges, Pay{.alt = true});
    EXPECT_FALSE(refused.response.paid());
    EXPECT_TRUE(refused.hasIssueContaining("condition isn't met"));
    CAST(offTurn, "Test Night", other);
    Paid paid = pay(other, offTurn, ges, Pay{.alt = true});
    EXPECT_TRUE(paid.response.paid()) << paid.response.DebugString();
}

TEST_F(AltCostTest, UnreadableStaticStaysManual)
{
    startGame();
    Server_Player *p = players[0];
    CAST(spell, "Test Odd", p);
    GameEventStorage ges;
    Paid paid = pay(p, spell, ges, Pay{.alt = true});
    EXPECT_FALSE(paid.response.paid());
    EXPECT_TRUE(paid.hasIssueContaining("param:ManaRestriction"));
}

TEST_F(AltCostTest, KickerStillAddsToTheAlternativeCost)
{
    startGame();
    Server_Player *p = players[0];
    CAST(spell, "Test Kick", p);
    setPool(p, "g", 1);
    setPool(p, "c", 1);
    GameEventStorage previewEvents;
    Paid preview = pay(p, spell, previewEvents, Pay{.preview = true, .kicks = 1, .alt = true});
    EXPECT_EQ(preview.response.cost(), "G 1");
    EXPECT_EQ(preview.response.kicks_paid(), 1);
}

TEST_F(AltCostTest, AutomationOffRefuses)
{
    startGame(false, false);
    Server_Player *p = players[0];
    CAST(spell, "Test Life", p);
    GameEventStorage ges;
    EXPECT_EQ(pay(p, spell, ges, Pay{.alt = true}).code, Response::RespFunctionNotAllowed);
}
