/** @file delayed_trigger_test.cpp
 *  @brief Tests for delayed triggers (DELAY-S1): support check, one-shot offer at the named phase, carried cards,
 *         ThisTurn lapse, NextTurn arming, undo and refusals. Made-up cards.
 *  @ingroup Tests
 */

#include "game/server_effect_statics.h"
#include "game/effect_handler.h"
#include "game/game_config.h"
#include "game/server_arrow.h"
#include "game/server_card.h"
#include "game/server_cardzone.h"
#include "game/server_counter.h"
#include "game/server_game.h"
#include "game/server_player.h"
#include "game/server_combat_restrictions.h"
#include "game/server_keyword_statics.h"
#include "server_abstractuserinterface.h"
#include "server_response_containers.h"
#include "server_room.h"
#include "server_test_helpers.h"

#include <gtest/gtest.h>
#include <libcockatrice/deck_list/deck_list.h>
#include <libcockatrice/protocol/pb/command_create_arrow.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_resolve_card.pb.h>
#include <libcockatrice/protocol/pb/command_undo_resolve.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_user.pb.h>
#include <libcockatrice/rng/rng_abstract.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/effect_registry.h>
#include <libcockatrice/rules/effects/effect_static.h>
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
    {"tide", "Name:Test Tide\nManaCost:1 W\nTypes:Sorcery\nA:SP$ GainLife | LifeAmount$ 1 | SubAbility$ Delay\n"
             "SVar:Delay:DB$ DelayedTrigger | Mode$ Phase | Phase$ Upkeep | ValidPlayer$ You | Execute$ Heal | TriggerDescription$ At your next upkeep, gain 2 life.\n"
             "SVar:Heal:DB$ GainLife | Defined$ You | LifeAmount$ 2\n"},
    {"lull", "Name:Test Lull\nManaCost:1 W\nTypes:Sorcery\nA:SP$ GainLife | LifeAmount$ 1 | SubAbility$ Delay\n"
             "SVar:Delay:DB$ DelayedTrigger | Mode$ Phase | Phase$ Upkeep | ValidPlayer$ You | ThisTurn$ True | Execute$ Heal\n"
             "SVar:Heal:DB$ GainLife | Defined$ You | LifeAmount$ 2\n"},
    {"later", "Name:Test Later\nManaCost:1 W\nTypes:Sorcery\nA:SP$ GainLife | LifeAmount$ 1 | SubAbility$ Delay\n"
              "SVar:Delay:DB$ DelayedTrigger | Mode$ Phase | Phase$ Upkeep | ValidPlayer$ Player | NextTurn$ True | Execute$ Heal\n"
              "SVar:Heal:DB$ GainLife | Defined$ You | LifeAmount$ 2\n"},
    {"doom", "Name:Test Doom\nManaCost:1 B\nTypes:Sorcery\nA:SP$ Tap | ValidTgts$ Creature | SubAbility$ Delay\n"
             "SVar:Delay:DB$ DelayedTrigger | Mode$ Phase | Phase$ End of Turn | RememberObjects$ Targeted | Execute$ Kill | TriggerDescription$ Destroy it at end of turn.\n"
             "SVar:Kill:DB$ Destroy | Defined$ DelayTriggerRememberedLKI\n"},
    {"odd", "Name:Test Odd\nManaCost:1 B\nTypes:Sorcery\nA:SP$ GainLife | LifeAmount$ 1 | SubAbility$ Delay\n"
            "SVar:Delay:DB$ DelayedTrigger | Mode$ ChangesZone | Origin$ Any | Destination$ Graveyard | Execute$ Heal\n"
            "SVar:Heal:DB$ GainLife | Defined$ You | LifeAmount$ 2\n"},
    {"bear", "Name:Test Bear\nManaCost:1 G\nTypes:Creature Bear\nPT:2/2\n"},
};

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Tide", "Test Tide", "Test Lull", "Test Later", "Test Doom", "Test Odd"}) {
        deck.addCard(name, "main");
    }
    for (int i = 0; i < 6; ++i) {
        deck.addCard("Test Bear", "main");
    }
    return deck.writeToString_Native().toStdString();
}

class DelayedTriggerTest : public ::testing::Test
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
        for (const auto &script : kScripts) {
            server.library.addScript(script[0], script[1]);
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

    static int life(Server_Player *player)
    {
        return player->getCounters().value(Server_Player::LIFE_COUNTER_ID)->getCount();
    }

    static Response::ResponseCode arrow(Server_Player *player, const Server_Card *spell, Server_ArrowTarget *target)
    {
        Command_CreateArrow cmd;
        cmd.set_start_player_id(spell->getZone()->getPlayer()->getPlayerId());
        cmd.set_start_zone(ZoneNames::STACK);
        cmd.set_start_card_id(spell->getId());
        if (const auto *card = dynamic_cast<Server_Card *>(target)) {
            cmd.set_target_player_id(card->getZone()->getPlayer()->getPlayerId());
            cmd.set_target_zone(card->getZone()->getName().toStdString());
            cmd.set_target_card_id(card->getId());
        } else {
            cmd.set_target_player_id(dynamic_cast<Server_Player *>(target)->getPlayerId());
        }
        ResponseContainer rc(0);
        GameEventStorage ges;
        return player->cmdCreateArrow(cmd, rc, ges);
    }

    static int count(Server_Player *player, const char *zone, const QString &name)
    {
        int n = 0;
        for (const Server_Card *card : player->getZones().value(zone)->getCards()) {
            n += card->getName() == name ? 1 : 0;
        }
        return n;
    }

    static Response::ResponseCode resolve(Server_Player *player, Server_Card *card, GameEventStorage &ges)
    {
        Command_ResolveCard cmd;
        cmd.set_card_id(card->getId());
        ResponseContainer rc(0);
        return player->cmdResolveCard(cmd, rc, ges);
    }

    static QString refusalOf(const GameEventStorage &ges)
    {
        for (const auto *item : ges.getGameEventList()) {
            const GameEvent &event = item->getGameEvent();
            if (event.HasExtension(Event_GameLogNotice::ext) &&
                event.GetExtension(Event_GameLogNotice::ext).notice_type() == Event_GameLogNotice::RESOLVE_REFUSED) {
                return QString::fromStdString(event.GetExtension(Event_GameLogNotice::ext).reason());
            }
        }
        return {};
    }

    static Response::ResponseCode undoResolve(Server_Player *player)
    {
        Command_UndoResolve cmd;
        ResponseContainer rc(0);
        GameEventStorage ges;
        return player->cmdUndoResolve(cmd, rc, ges);
    }
};


int offersOn(Server_Player *player)
{
    int n = 0;
    for (const Server_Card *card : player->getZones().value(ZoneNames::STACK)->getCards()) {
        n += card->isOfferedTrigger() ? 1 : 0;
    }
    return n;
}

Server_Card *firstOffer(Server_Player *player)
{
    for (Server_Card *card : player->getZones().value(ZoneNames::STACK)->getCards()) {
        if (card->isOfferedTrigger()) {
            return card;
        }
    }
    return nullptr;
}

TEST_F(DelayedTriggerTest, SupportCheck)
{
    using rules::DelayedTriggerSpec;
    using rules::ScriptAbility;
    const QMap<QString, QString> svars = {
        {"Ok", "DB$ DelayedTrigger | Mode$ Phase | Phase$ End Of Turn | Execute$ Heal"},
        {"Carry", "DB$ DelayedTrigger | Mode$ Phase | Phase$ Upkeep | RememberObjects$ Remembered | Execute$ Kill"},
        {"Odd", "DB$ DelayedTrigger | Mode$ ChangesZone | Execute$ Heal"},
        {"Triggered", "DB$ DelayedTrigger | Mode$ Phase | Phase$ Upkeep | RememberObjects$ TriggeredCardLKICopy | Execute$ Kill"},
        {"Clean", "DB$ DelayedTrigger | Mode$ Phase | Phase$ Cleanup | Execute$ Heal"},
        {"Param", "DB$ DelayedTrigger | Mode$ Phase | Phase$ Upkeep | Bogus$ X | Execute$ Heal"},
        {"Heal", "DB$ GainLife | Defined$ You | LifeAmount$ 2"},
        {"Kill", "DB$ Destroy | Defined$ Remembered"},
    };
    auto parse = [&](const char *name) { return DelayedTriggerSpec::parse(ScriptAbility::parse(svars.value(name)), svars); };
    const DelayedTriggerSpec ok = parse("Ok");
    EXPECT_TRUE(ok.supported()) << ok.reasons.join(",").toStdString();
    EXPECT_EQ(ok.svar, QString("Ok"));
    EXPECT_TRUE(parse("Carry").supported());
    EXPECT_TRUE(parse("Odd").reasons.contains("delayed:mode.ChangesZone"));
    EXPECT_TRUE(parse("Triggered").reasons.contains("delayed:RememberObjects.TriggeredCardLKICopy"));
    EXPECT_FALSE(parse("Clean").supported());
    EXPECT_TRUE(parse("Param").reasons.contains("param:DelayedTrigger.Bogus"));
    // A link that is not an SVar (an A: line) names its reason.
    EXPECT_TRUE(DelayedTriggerSpec::parse(ScriptAbility::parse("SP$ DelayedTrigger | Mode$ Phase | Phase$ Upkeep | Execute$ Heal"), svars)
                    .reasons.contains("delayed:ability-line"));
}

TEST_F(DelayedTriggerTest, FiresOnceAtTheNamedPhaseAndIsThenGone)
{
    startGame();
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], put(players[0], "Test Tide", ZoneNames::STACK), ges), Response::RespOk)
        << refusalOf(ges).toStdString();
    ASSERT_EQ(game->getEffectStatics().size(), 1);
    EXPECT_TRUE(game->getEffectStatics()[0].delayed);
    EXPECT_EQ(offersOn(players[0]), 0);

    game->setActivePhase(1);
    ASSERT_EQ(offersOn(players[0]), 1);
    EXPECT_EQ(offersOn(players[1]), 0);
    game->setActivePhase(1); // the same phase again offers nothing more
    EXPECT_EQ(offersOn(players[0]), 1);

    const int before = life(players[0]);
    GameEventStorage ges2;
    ASSERT_EQ(resolve(players[0], firstOffer(players[0]), ges2), Response::RespOk) << refusalOf(ges2).toStdString();
    EXPECT_EQ(life(players[0]), before + 2);
    GameEventStorage ges3;
    game->recomputeStatics(ges3);
    EXPECT_TRUE(game->getEffectStatics().isEmpty()) << "a fired trigger is removed once its offer is dealt with";
}

TEST_F(DelayedTriggerTest, SurvivesTheTurnUnlessThisTurnOnlyAndNextTurnWaits)
{
    startGame();
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], put(players[0], "Test Tide", ZoneNames::STACK), ges), Response::RespOk);
    ASSERT_EQ(resolve(players[0], put(players[0], "Test Lull", ZoneNames::STACK), ges), Response::RespOk);
    ASSERT_EQ(resolve(players[0], put(players[0], "Test Later", ZoneNames::STACK), ges), Response::RespOk);
    ASSERT_EQ(game->getEffectStatics().size(), 3);
    // NextTurn$ does not fire this turn.
    game->setActivePhase(1);
    EXPECT_EQ(offersOn(players[0]), 2) << "Tide and Lull fire; Later is not armed yet";
    game->setActivePlayer(1);
    // The ThisTurn one lapsed; Tide's offer is still on the stack so it stays; Later is armed.
    int delayedLeft = 0;
    for (const EffectStatic &entry : game->getEffectStatics()) {
        delayedLeft += entry.delayed ? 1 : 0;
        EXPECT_TRUE(entry.armed);
    }
    EXPECT_EQ(delayedLeft, 2);
}

TEST_F(DelayedTriggerTest, UndoRemovesTheRegistration)
{
    startGame();
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], put(players[0], "Test Tide", ZoneNames::STACK), ges), Response::RespOk);
    ASSERT_EQ(game->getEffectStatics().size(), 1);
    ASSERT_EQ(undoResolve(players[0]), Response::RespOk);
    EXPECT_TRUE(game->getEffectStatics().isEmpty());
}

TEST_F(DelayedTriggerTest, CarriesTheTargetedCardIntoTheTrigger)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Doom", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    ASSERT_EQ(game->getEffectStatics().size(), 1);
    EXPECT_EQ(game->getEffectStatics()[0].remembered.size(), 1);
    game->setActivePhase(10);
    ASSERT_EQ(offersOn(players[0]), 1);
    GameEventStorage ges2;
    ASSERT_EQ(resolve(players[0], firstOffer(players[0]), ges2), Response::RespOk) << refusalOf(ges2).toStdString();
    EXPECT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 0);
    EXPECT_EQ(count(players[0], ZoneNames::GRAVE, "Test Bear"), 1);
}

TEST_F(DelayedTriggerTest, AnUnreadModeStaysManual)
{
    startGame();
    GameEventStorage ges;
    // The whole spell is refused, so nothing is registered.
    EXPECT_NE(resolve(players[0], put(players[0], "Test Odd", ZoneNames::STACK), ges), Response::RespOk);
    EXPECT_TRUE(game->getEffectStatics().isEmpty());
}

} // namespace
