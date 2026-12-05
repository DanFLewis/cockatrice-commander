/** @file effect_handler_test.cpp
 *  @brief Tests for the effect handler seam (docs/forge-rules.md, "Effect handlers"): a family registered
 *         from its own files is used by the support check, the resolver and undo. Scripts are made-up
 *         cards in Forge syntax; `TestFizz` is not a Forge API.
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

const char *kFizz = "Name:Test Fizz\nManaCost:W\nTypes:Sorcery\nA:SP$ TestFizz | Amount$ 5\n";
const char *kFizzSac = "Name:Test Fizz Sac\nManaCost:W\nTypes:Sorcery\nA:SP$ TestFizz | Amount$ 1 | SubAbility$ DBSac\n"
                       "SVar:DBSac:DB$ Sacrifice | SacValid$ Creature | Defined$ You\n";

/// What the fake family saw, so the tests can tell its code ran.
struct FizzLog
{
    int checks = 0;
    int plans = 0;
    int executes = 0;
    int undos = 0;
    QString refuseUndo; ///< when set, checkUndo refuses with this
} fizzLog;

/// Gains the caster Amount$ life.
class FizzEffect : public PlannedEffect
{
public:
    FizzEffect(Server_Player *_player, int _amount) : player(_player), amount(_amount)
    {
    }
    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        ++fizzLog.executes;
        player->changeLife(amount, ges);
        ResolveUndoStep step;
        step.kind = ResolveUndoStep::Handler;
        step.handler = QStringLiteral("TestFizzFamily");
        step.playerId = player->getPlayerId();
        step.data.insert(QStringLiteral("amount"), amount);
        undoSteps.append(step);
    }

private:
    Server_Player *player;
    int amount;
};

class FizzHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return QStringLiteral("TestFizzFamily");
    }
    QStringList apis() const override
    {
        return {QStringLiteral("TestFizz")};
    }
    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        ++fizzLog.plans;
        out.effects.append(std::make_shared<FizzEffect>(ctx.caster, link.param(QStringLiteral("Amount")).toInt()));
        return {};
    }
    QString checkUndo(Server_Game *, const ResolveUndoStep &) const override
    {
        return fizzLog.refuseUndo;
    }
    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges) const override
    {
        ++fizzLog.undos;
        effecthandlers::findLivePlayer(game, step.playerId)
            ->changeLife(-step.data.value(QStringLiteral("amount")).toInt(), ges);
    }
};

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Fizz", "Test Fizz Sac"}) {
        deck.addCard(name, "main");
    }
    for (int i = 0; i < 10; ++i) {
        deck.addCard("Forest", "main");
    }
    return deck.writeToString_Native().toStdString();
}

class EffectHandlerTest : public ::testing::Test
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
        fizzLog = {};
        server.library.addScript("fizz", kFizz);
        server.library.addScript("fizzsac", kFizzSac);
        server.library.addScript("forest", "Name:Forest\nTypes:Basic Land Forest\n");
        for (int i = 0; i < 3; ++i) {
            users[i].set_name(std::string(1, char('A' + i)));
            users[i].set_user_level(ServerInfo_User::IsRegistered);
            uis[i] = new QuietUserInterface(&server, users[i]);
        }
    }

    void TearDown() override
    {
        unregister();
        delete game;
        for (auto *ui : uis) {
            delete ui;
        }
        rng = nullptr;
    }

    static void registerFizz(bool changesBoard = false)
    {
        rules::EffectCheck check;
        check.check = [](const rules::ScriptAbility &ability, bool) {
            ++fizzLog.checks;
            return ability.has(QStringLiteral("Bad")) ? QStringList{QStringLiteral("test:bad")} : QStringList{};
        };
        check.changesBoard = changesBoard;
        rules::EffectRegistry::instance().add(QStringLiteral("TestFizz"), check);
        EffectHandlerRegistry::instance().add(std::make_shared<FizzHandler>());
    }

    static void unregister()
    {
        rules::EffectRegistry::instance().remove(QStringLiteral("TestFizz"));
        EffectHandlerRegistry::instance().remove(QStringLiteral("TestFizzFamily"));
    }

    const rules::CardFace &face(const QString &name) const
    {
        const auto lookup = server.library.find(name);
        EXPECT_TRUE(lookup);
        return lookup.script->faces[lookup.face];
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

    /// Moves the first card called @p name from the library to @p player's stack.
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
                return stack->getCards().isEmpty() ? nullptr : stack->getCards().first();
            }
        }
        ADD_FAILURE() << "no " << name.toStdString();
        return nullptr;
    }

    static int life(Server_Player *player)
    {
        return player->getCounters().value(Server_Player::LIFE_COUNTER_ID)->getCount();
    }

    static Response::ResponseCode resolve(Server_Player *player, Server_Card *card)
    {
        Command_ResolveCard cmd;
        cmd.set_card_id(card ? card->getId() : 12345);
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
};

TEST_F(EffectHandlerTest, UnregisteredApiIsUnsupported)
{
    const QStringList reasons = rules::checkAbilityLink(rules::ScriptAbility::parse("SP$ TestFizz | Amount$ 5"));
    EXPECT_TRUE(reasons.contains(QStringLiteral("api:TestFizz"))) << reasons.join(", ").toStdString();
    EXPECT_FALSE(rules::checkSupport(face("Test Fizz")).abilities.first().supported);
}

TEST_F(EffectHandlerTest, SupportCheckUsesTheRegisteredCheck)
{
    registerFizz();
    EXPECT_TRUE(rules::checkAbilityLink(rules::ScriptAbility::parse("SP$ TestFizz | Amount$ 5")).isEmpty());
    EXPECT_EQ(rules::checkAbilityLink(rules::ScriptAbility::parse("SP$ TestFizz | Bad$ True")),
              QStringList{QStringLiteral("test:bad")});
    EXPECT_TRUE(rules::checkSupport(face("Test Fizz")).abilities.first().supported);
    EXPECT_GE(fizzLog.checks, 3);
}

TEST_F(EffectHandlerTest, ChangesBoardFlagFeedsThePickOrderCheck)
{
    registerFizz(false);
    EXPECT_TRUE(rules::checkSupport(face("Test Fizz Sac")).abilities.first().supported);
    registerFizz(true);
    const rules::AbilitySupport a = rules::checkSupport(face("Test Fizz Sac")).abilities.first();
    EXPECT_FALSE(a.supported);
    EXPECT_TRUE(a.reasons.contains(QStringLiteral("prompt:after-testfizz"))) << a.reasons.join(", ").toStdString();
}

TEST_F(EffectHandlerTest, ResolveAndUndoUseTheRegisteredHandler)
{
    registerFizz();
    startGame();
    Server_Card *fizz = cast(players[0], "Test Fizz");
    ASSERT_NE(fizz, nullptr);
    ASSERT_EQ(resolve(players[0], fizz), Response::RespOk);
    EXPECT_EQ(fizzLog.plans, 1);
    EXPECT_EQ(fizzLog.executes, 1);
    EXPECT_EQ(life(players[0]), 45);

    // The handler's checkUndo can refuse, and then nothing changes.
    fizzLog.refuseUndo = QStringLiteral("the fizz went flat");
    EXPECT_EQ(undoResolve(players[0]), Response::RespContextError);
    EXPECT_EQ(fizzLog.undos, 0);
    EXPECT_EQ(life(players[0]), 45);

    fizzLog.refuseUndo.clear();
    ASSERT_EQ(undoResolve(players[0]), Response::RespOk);
    EXPECT_EQ(fizzLog.undos, 1);
    EXPECT_EQ(life(players[0]), 40);
    EXPECT_EQ(players[0]->getZones().value(ZoneNames::STACK)->getCards().size(), 1);
}

TEST_F(EffectHandlerTest, TapAndUntapAreRegisteredBuiltIns)
{
    EXPECT_NE(rules::EffectRegistry::instance().find(QStringLiteral("Tap")), nullptr);
    EXPECT_NE(rules::EffectRegistry::instance().find(QStringLiteral("Untap")), nullptr);
    EXPECT_NE(EffectHandlerRegistry::instance().find(QStringLiteral("Tap")), nullptr);
    EXPECT_NE(EffectHandlerRegistry::instance().find(QStringLiteral("Untap")), nullptr);
    // Same reasons as before the move into effects/tap_untap.cpp.
    EXPECT_EQ(rules::checkAbilityLink(rules::ScriptAbility::parse("SP$ Tap | ValidTgts$ Creature")), QStringList{});
    EXPECT_EQ(rules::checkAbilityLink(rules::ScriptAbility::parse("SP$ Tap | Defined$ Self")),
              (QStringList{QStringLiteral("param:Tap.Defined"), QStringLiteral("targets:none")}));
    EXPECT_EQ(rules::checkAbilityLink(rules::ScriptAbility::parse("SP$ Untap | ValidTgts$ Player")),
              QStringList{QStringLiteral("valid:Player")});
}

} // namespace
