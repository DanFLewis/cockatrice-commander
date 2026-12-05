/** @file event_triggers_test.cpp
 *  @brief Drawn, Taps, LifeGained and BecomesTarget triggers offered for manual play (TRIG-S9).
 *         Has its own scripts and deck; scripts are made-up cards in Forge syntax.
 *  @ingroup Tests
 */

#include "game/game_config.h"
#include "game/server_arrow.h"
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
#include <iostream>
#include <QString>
#include <gtest/gtest.h>
#include <libcockatrice/deck_list/deck_list.h>
#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/command_attach_card.pb.h>
#include <libcockatrice/protocol/pb/command_create_arrow.pb.h>
#include <libcockatrice/protocol/pb/command_concede.pb.h>
#include <libcockatrice/protocol/pb/command_create_token.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_draw_cards.pb.h>
#include <libcockatrice/protocol/pb/command_inc_counter.pb.h>
#include <libcockatrice/protocol/pb/command_flip_card.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_attr.pb.h>
#include <libcockatrice/protocol/pb/event_set_card_attr.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_resolve_card.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_counter.pb.h>
#include <libcockatrice/protocol/pb/command_undo_resolve.pb.h>
#include <libcockatrice/protocol/pb/event_delete_arrow.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/game_commands.pb.h>
#include <libcockatrice/protocol/pb/command_next_turn.pb.h>
#include <libcockatrice/protocol/pb/command_set_active_phase.pb.h>
#include <libcockatrice/protocol/pb/command_set_phase_stops.pb.h>
#include <libcockatrice/protocol/pb/game_event_container.pb.h>
#include <libcockatrice/protocol/pb/response.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_user.pb.h>
#include <libcockatrice/rng/rng_abstract.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/utility/game_role_info.h>
#include <libcockatrice/utility/zone_names.h>
#include <libcockatrice/protocol/pb/serverinfo_card.pb.h>
#include <libcockatrice/rules/script_support.h>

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
    void sendProtocolItem(const GameEventContainer &container) override
    {
        for (const GameEvent &event : container.event_list()) {
            if (event.HasExtension(Event_GameLogNotice::ext)) {
                notices.append(event.GetExtension(Event_GameLogNotice::ext).notice_type());
            }
        }
    }
    QList<int> notices;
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
    {"draw_mine", "Name:Test Draw Mine\nManaCost:2\nTypes:Artifact\n"
                  "T:Mode$ Drawn | ValidCard$ Card.YouCtrl | TriggerZones$ Battlefield | Execute$ TrigLife\n"
                  "SVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"draw_any", "Name:Test Draw Any\nManaCost:2\nTypes:Artifact\n"
                 "T:Mode$ Drawn | ValidPlayer$ Player | TriggerZones$ Battlefield | Execute$ TrigLife\n"
                 "SVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"draw_second", "Name:Test Draw Second\nManaCost:2\nTypes:Artifact\n"
                    "T:Mode$ Drawn | ValidCard$ Card.YouCtrl | Number$ 2 | TriggerZones$ Battlefield | Execute$ TrigLife\n"
                    "SVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"taps_self", "Name:Test Taps Self\nManaCost:2\nTypes:Artifact\n"
                  "T:Mode$ Taps | ValidCard$ Card.Self | Execute$ TrigLife\nSVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"taps_opp", "Name:Test Taps Opp\nManaCost:2\nTypes:Artifact\n"
                 "T:Mode$ Taps | ValidCard$ Artifact.OppCtrl | TriggerZones$ Battlefield | Execute$ TrigLife\n"
                 "SVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"life_you", "Name:Test Life You\nManaCost:2\nTypes:Artifact\n"
                 "T:Mode$ LifeGained | ValidPlayer$ You | TriggerZones$ Battlefield | Execute$ TrigLife\n"
                 "SVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"life_opp", "Name:Test Life Opp\nManaCost:2\nTypes:Artifact\n"
                 "T:Mode$ LifeGained | ValidPlayer$ Opponent | TriggerZones$ Battlefield | Execute$ TrigLife\n"
                 "SVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"target_self", "Name:Test Target Self\nManaCost:2\nTypes:Artifact\n"
                    "T:Mode$ BecomesTarget | ValidTarget$ Card.Self | ValidSource$ SpellAbility.OppCtrl | "
                    "TriggerZones$ Battlefield | Execute$ TrigLife\nSVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"target_first", "Name:Test Target First\nManaCost:2\nTypes:Artifact\n"
                     "T:Mode$ BecomesTarget | ValidTarget$ Card.Self | FirstTime$ True | TriggerZones$ Battlefield | "
                     "Execute$ TrigLife\nSVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"zall_enter", "Name:Test Zall Enter\nManaCost:2\nTypes:Artifact\n"
                   "T:Mode$ ChangesZoneAll | ValidCards$ Land.YouCtrl | Destination$ Battlefield | "
                   "TriggerZones$ Battlefield | Execute$ TrigLife\nSVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"zall_gy", "Name:Test Zall Graveyard\nManaCost:2\nTypes:Artifact\n"
                "T:Mode$ ChangesZoneAll | ValidCards$ Card.YouOwn | Origin$ Graveyard | Destination$ Any | "
                "TriggerZones$ Battlefield | Execute$ TrigLife\nSVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"zall_dies", "Name:Test Zall Dies\nManaCost:2\nTypes:Artifact\n"
                  "T:Mode$ ChangesZoneAll | ValidCards$ Card.YouCtrl | Origin$ Battlefield | Destination$ Graveyard | "
                  "TriggerZones$ Battlefield | Execute$ TrigLife\nSVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"zall_limit", "Name:Test Zall Limit\nManaCost:2\nTypes:Artifact\n"
                   "T:Mode$ ChangesZoneAll | ValidCards$ Land.YouCtrl | Destination$ Battlefield | ActivationLimit$ 1 | "
                   "TriggerZones$ Battlefield | Execute$ TrigLife\nSVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"zall_draw_any", "Name:Test Zall Draw Any\nManaCost:2\nTypes:Artifact\n"
                      "T:Mode$ ChangesZoneAll | ValidCards$ Card.YouOwn | Origin$ Library | Destination$ Hand | "
                      "TriggerZones$ Battlefield | Execute$ TrigLife\nSVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"zall_draw_land", "Name:Test Zall Draw Land\nManaCost:2\nTypes:Artifact\n"
                       "T:Mode$ ChangesZoneAll | ValidCards$ Land.YouOwn | Origin$ Library | Destination$ Hand | "
                       "TriggerZones$ Battlefield | Execute$ TrigLife\nSVar:TrigLife:DB$ GainLife | LifeAmount$ 1\n"},
    {"zall_exile", "Name:Test Zall Exile\nManaCost:2\nTypes:Sorcery\n"
                   "A:SP$ ChangeZoneAll | ChangeType$ Land | Origin$ Graveyard | Destination$ Exile\n"},
    {"bolt", "Name:Test Bolt\nManaCost:R\nTypes:Instant\n"},
    {"forest", "Name:Forest\nTypes:Basic Land Forest\n"},
};

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Draw Mine", "Test Draw Any", "Test Draw Second", "Test Taps Self", "Test Taps Opp",
                             "Test Life You", "Test Life Opp", "Test Target Self", "Test Target First", "Test Bolt",
                             "Test Zall Enter", "Test Zall Graveyard", "Test Zall Dies", "Test Zall Limit",
                             "Test Zall Draw Any", "Test Zall Draw Land", "Test Zall Exile"}) {
        deck.addCard(name, "main");
    }
    for (int i = 0; i < 20; ++i) {
        deck.addCard("Forest", "main");
    }
    return deck.writeToString_Native().toStdString();
}

class EventTriggersTest : public ::testing::Test
{
protected:
    LowestRng testRng;
    ScriptedServer server;
    Server_Room room{0, 0, "", "", "", "", false, "", {}, &server};
    ServerInfo_User users[3];
    QuietUserInterface *uis[3] = {};
    Server_Game *game = nullptr;
    Server_Player *players[3] = {};
    ResponseContainer rc{0};

    void SetUp() override
    {
        rng = &testRng;
        for (const auto &[path, text] : kScripts) {
            server.library.addScript(path, text);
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

    void startGame(bool automate = true)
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
                          .automateCardEffects = automate};
        game = new Server_Game(config, &room);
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
        ASSERT_EQ(game->getActivePlayer(), players[0]->getPlayerId());
    }

    static Server_CardZone *zone(Server_Player *player, const char *name)
    {
        return player->getZones().value(name, nullptr);
    }

    /// Moves the first card called @p name from the library to @p to (a zone name) outside any command.
    static Server_Card *place(Server_Player *player, const QString &name, const char *to)
    {
        for (const char *from : {ZoneNames::DECK, ZoneNames::HAND}) {
            const QList<Server_Card *> cards = zone(player, from)->getCards();
            for (int index = 0; index < cards.size(); ++index) {
                if (cards[index]->getName() != name || from == to) {
                    continue;
                }
                const QList<Server_Card *> before = zone(player, to)->getCards();
                CardToMove move;
                move.set_card_id(index); // hidden zones address a card by position
                GameEventStorage ges;
                EXPECT_EQ(player->moveCard(ges, zone(player, from), {&move}, zone(player, to), 0, 0), Response::RespOk);
                for (Server_Card *card : zone(player, to)->getCards()) {
                    if (!before.contains(card)) {
                        return card;
                    }
                }
            }
        }
        ADD_FAILURE() << "no " << name.toStdString();
        return nullptr;
    }

    Response::ResponseCode send(Server_Player *player, const GameCommand &command)
    {
        GameEventStorage ges;
        const Response::ResponseCode response = player->processGameCommand(command, rc, ges);
        ges.sendToGame(game);
        return response;
    }

    Response::ResponseCode drawCmd(Server_Player *player, int number)
    {
        GameCommand command;
        command.MutableExtension(Command_DrawCards::ext)->set_number(number);
        return send(player, command);
    }

    Response::ResponseCode tapCmd(Server_Player *player, Server_Card *card, bool tapped)
    {
        GameCommand command;
        auto *cmd = command.MutableExtension(Command_SetCardAttr::ext);
        cmd->set_zone(ZoneNames::TABLE);
        cmd->set_card_id(card->getId());
        cmd->set_attribute(AttrTapped);
        cmd->set_attr_value(tapped ? "1" : "0");
        return send(player, command);
    }

    /// A client's Command_MoveCard of @p cards in one command, from @p from to the same player's @p to.
    Response::ResponseCode moveCmd(Server_Player *player, const QList<Server_Card *> &cards, const char *from,
                                   const char *to)
    {
        GameCommand command;
        auto *cmd = command.MutableExtension(Command_MoveCard::ext);
        cmd->set_start_player_id(player->getPlayerId());
        cmd->set_start_zone(from);
        for (const Server_Card *card : cards) {
            cmd->mutable_cards_to_move()->add_card()->set_card_id(card->getId());
        }
        cmd->set_target_player_id(player->getPlayerId());
        cmd->set_target_zone(to);
        cmd->set_x(0);
        cmd->set_y(0);
        return send(player, command);
    }

    Response::ResponseCode resolveCmd(Server_Player *player, Server_Card *card)
    {
        GameCommand command;
        auto *cmd = command.MutableExtension(Command_ResolveCard::ext);
        cmd->set_card_id(card->getId());
        return send(player, command);
    }

    Response::ResponseCode lifeCmd(Server_Player *player, int delta)
    {
        GameCommand command;
        auto *cmd = command.MutableExtension(Command_IncCounter::ext);
        cmd->set_counter_id(0);
        cmd->set_delta(delta);
        return send(player, command);
    }

    Response::ResponseCode arrowCmd(Server_Player *from, Server_Card *source, Server_Player *to, Server_Card *target)
    {
        GameCommand command;
        auto *cmd = command.MutableExtension(Command_CreateArrow::ext);
        cmd->set_start_player_id(from->getPlayerId());
        cmd->set_start_zone(ZoneNames::STACK);
        cmd->set_start_card_id(source->getId());
        cmd->set_target_player_id(to->getPlayerId());
        cmd->set_target_zone(ZoneNames::TABLE);
        cmd->set_target_card_id(target->getId());
        return send(from, command);
    }

    static QList<Server_Card *> offers(Server_Player *player)
    {
        QList<Server_Card *> result;
        for (Server_Card *card : zone(player, ZoneNames::STACK)->getCards()) {
            if (card->isOfferedTrigger()) {
                result.append(card);
            }
        }
        return result;
    }
};

TEST_F(EventTriggersTest, DrawnOffersWatchersByWhoDrew)
{
    startGame();
    place(players[0], "Test Draw Mine", ZoneNames::TABLE);
    place(players[0], "Test Draw Second", ZoneNames::TABLE);
    place(players[1], "Test Draw Any", ZoneNames::TABLE);

    ASSERT_EQ(drawCmd(players[0], 2), Response::RespOk);
    EXPECT_EQ(offers(players[0]).size(), 2) << "one offer per card drawn; Number$ stays manual";
    EXPECT_EQ(offers(players[1]).size(), 2) << "the any-player watcher sees both";
    for (Server_Card *offer : offers(players[0])) {
        EXPECT_EQ(offer->getName(), "Test Draw Mine");
        EXPECT_FALSE(offer->getAnnotation().contains("Forest")) << "the drawn card is never named";
    }

    ASSERT_EQ(drawCmd(players[1], 1), Response::RespOk);
    EXPECT_EQ(offers(players[0]).size(), 2) << "an opponent's draw is not 'you draw'";
    EXPECT_EQ(offers(players[1]).size(), 3);
}

TEST_F(EventTriggersTest, TapsOffersOnlyWhenAnUntappedPermanentIsTapped)
{
    startGame();
    Server_Card *self = place(players[0], "Test Taps Self", ZoneNames::TABLE);
    Server_Card *other = place(players[0], "Test Taps Opp", ZoneNames::TABLE);
    place(players[1], "Test Taps Opp", ZoneNames::TABLE);

    ASSERT_EQ(tapCmd(players[0], self, true), Response::RespOk);
    ASSERT_EQ(offers(players[0]).size(), 1);
    EXPECT_EQ(offers(players[0])[0]->getName(), "Test Taps Self");
    EXPECT_EQ(offers(players[1]).size(), 1) << "only the opponent-artifact watcher sees it; Card.Self watches itself";

    ASSERT_EQ(tapCmd(players[0], self, true), Response::RespOk);
    EXPECT_EQ(offers(players[0]).size(), 1) << "already tapped: nothing new";
    ASSERT_EQ(tapCmd(players[0], self, false), Response::RespOk);
    EXPECT_EQ(offers(players[0]).size(), 1) << "untapping is not tapping";

    ASSERT_EQ(tapCmd(players[0], other, true), Response::RespOk);
    EXPECT_EQ(offers(players[1]).size(), 2) << "the opponent's watcher sees my artifact tap";
    EXPECT_EQ(offers(players[0]).size(), 1) << "my own watcher wants an opponent's artifact";
}

TEST_F(EventTriggersTest, LifeGainedOffersOnlyForGains)
{
    startGame();
    place(players[0], "Test Life You", ZoneNames::TABLE);
    place(players[1], "Test Life Opp", ZoneNames::TABLE);

    ASSERT_EQ(lifeCmd(players[0], -3), Response::RespOk);
    EXPECT_TRUE(offers(players[0]).isEmpty());
    EXPECT_TRUE(offers(players[1]).isEmpty());

    ASSERT_EQ(lifeCmd(players[0], 5), Response::RespOk);
    EXPECT_EQ(offers(players[0]).size(), 1) << "one gain, however large";
    EXPECT_EQ(offers(players[1]).size(), 1) << "an opponent gained life";

    ASSERT_EQ(lifeCmd(players[1], 2), Response::RespOk);
    EXPECT_EQ(offers(players[0]).size(), 1) << "my watcher wants my own gain";
    EXPECT_EQ(offers(players[1]).size(), 1) << "the opponent watcher wants an opponent's gain; player 1 is not their own opponent";
}

TEST_F(EventTriggersTest, BecomesTargetNeedsAnArrowFromAStackCard)
{
    startGame();
    Server_Card *watcher = place(players[0], "Test Target Self", ZoneNames::TABLE);
    place(players[0], "Test Target First", ZoneNames::TABLE);
    Server_Card *mine = place(players[0], "Test Bolt", ZoneNames::STACK);
    Server_Card *theirs = place(players[1], "Test Bolt", ZoneNames::STACK);

    ASSERT_EQ(arrowCmd(players[0], mine, players[0], watcher), Response::RespOk);
    EXPECT_TRUE(offers(players[0]).isEmpty()) << "my own spell is not an opponent's source";

    ASSERT_EQ(arrowCmd(players[1], theirs, players[0], watcher), Response::RespOk);
    ASSERT_EQ(offers(players[0]).size(), 1);
    EXPECT_EQ(offers(players[0])[0]->getName(), "Test Target Self");
    EXPECT_EQ(offers(players[0])[0]->getOfferedTriggerSource(), watcher);
}

TEST_F(EventTriggersTest, ChangesZoneAllOffersOncePerBatch)
{
    startGame();
    place(players[0], "Test Zall Enter", ZoneNames::TABLE);
    place(players[0], "Test Zall Limit", ZoneNames::TABLE);
    place(players[1], "Test Zall Enter", ZoneNames::TABLE);
    Server_Card *a = place(players[0], "Forest", ZoneNames::HAND);
    Server_Card *b = place(players[0], "Forest", ZoneNames::HAND);
    Server_Card *c = place(players[0], "Forest", ZoneNames::HAND);

    ASSERT_EQ(moveCmd(players[0], {a, b}, ZoneNames::HAND, ZoneNames::TABLE), Response::RespOk);
    ASSERT_EQ(offers(players[0]).size(), 1) << "two lands moved together are one batch; ActivationLimit$ stays manual";
    EXPECT_EQ(offers(players[0])[0]->getName(), "Test Zall Enter");
    EXPECT_TRUE(offers(players[1]).isEmpty()) << "my lands are not 'lands you control' for them";

    ASSERT_EQ(moveCmd(players[0], {c}, ZoneNames::HAND, ZoneNames::TABLE), Response::RespOk);
    EXPECT_EQ(offers(players[0]).size(), 2) << "the next batch is another offer";

    ASSERT_EQ(moveCmd(players[0], {a}, ZoneNames::TABLE, ZoneNames::TABLE), Response::RespOk);
    EXPECT_EQ(offers(players[0]).size(), 2) << "reordering inside the battlefield changes no zone";
}

TEST_F(EventTriggersTest, ChangesZoneAllReadsOriginDestinationAndOwner)
{
    startGame();
    place(players[0], "Test Zall Graveyard", ZoneNames::TABLE);
    Server_Card *a = place(players[0], "Forest", ZoneNames::GRAVE);
    Server_Card *b = place(players[0], "Forest", ZoneNames::GRAVE);
    Server_Card *theirs = place(players[1], "Forest", ZoneNames::GRAVE);

    ASSERT_EQ(moveCmd(players[1], {theirs}, ZoneNames::GRAVE, ZoneNames::EXILE), Response::RespOk);
    EXPECT_TRUE(offers(players[0]).isEmpty()) << "their graveyard card is not 'one of your cards'";

    ASSERT_EQ(moveCmd(players[0], {a, b}, ZoneNames::GRAVE, ZoneNames::EXILE), Response::RespOk);
    EXPECT_EQ(offers(players[0]).size(), 1);

    Server_Card *c = place(players[0], "Forest", ZoneNames::HAND);
    ASSERT_EQ(moveCmd(players[0], {c}, ZoneNames::HAND, ZoneNames::GRAVE), Response::RespOk);
    EXPECT_EQ(offers(players[0]).size(), 1) << "entering a graveyard is not leaving one";
}

TEST_F(EventTriggersTest, ChangesZoneAllLeaversSeeTheBatchTheyLeaveWith)
{
    startGame();
    Server_Card *watcher = place(players[0], "Test Zall Dies", ZoneNames::TABLE);
    Server_Card *land = place(players[0], "Forest", ZoneNames::TABLE);

    ASSERT_EQ(moveCmd(players[0], {watcher, land}, ZoneNames::TABLE, ZoneNames::GRAVE), Response::RespOk);
    ASSERT_EQ(offers(players[0]).size(), 1) << "the watcher saw itself and the land leave in one batch";
    EXPECT_EQ(offers(players[0])[0]->getName(), "Test Zall Dies");
}

TEST_F(EventTriggersTest, ChangesZoneAllHidesWhatAHiddenMoveHolds)
{
    startGame();
    place(players[0], "Test Zall Draw Any", ZoneNames::TABLE);
    place(players[0], "Test Zall Draw Land", ZoneNames::TABLE);
    ASSERT_EQ(drawCmd(players[0], 1), Response::RespOk);
    ASSERT_EQ(offers(players[0]).size(), 1) << "a draw names no card, so only the card-agnostic watcher offers";
    EXPECT_EQ(offers(players[0])[0]->getName(), "Test Zall Draw Any");
}

TEST_F(EventTriggersTest, ChangesZoneAllOffersAfterAResolve)
{
    startGame();
    place(players[0], "Test Zall Graveyard", ZoneNames::TABLE);
    place(players[0], "Test Zall Enter", ZoneNames::TABLE);
    place(players[0], "Forest", ZoneNames::GRAVE);
    place(players[0], "Forest", ZoneNames::GRAVE);
    Server_Card *spell = place(players[0], "Test Zall Exile", ZoneNames::STACK);

    ASSERT_EQ(resolveCmd(players[0], spell), Response::RespOk);
    EXPECT_EQ(zone(players[0], ZoneNames::EXILE)->getCards().size(), 2);
    ASSERT_EQ(offers(players[0]).size(), 1) << "both lands left the graveyard in one effect";
    EXPECT_EQ(offers(players[0])[0]->getName(), "Test Zall Graveyard");
}

TEST_F(EventTriggersTest, ChangesZoneAllAutomationOffOffersNothing)
{
    startGame(false);
    place(players[0], "Test Zall Enter", ZoneNames::TABLE);
    Server_Card *land = place(players[0], "Forest", ZoneNames::HAND);
    ASSERT_EQ(moveCmd(players[0], {land}, ZoneNames::HAND, ZoneNames::TABLE), Response::RespOk);
    EXPECT_TRUE(offers(players[0]).isEmpty());
    EXPECT_EQ(zone(players[0], ZoneNames::TABLE)->getCards().size(), 2) << "manual play still works";
}

TEST_F(EventTriggersTest, AutomationOffOffersNothing)
{
    startGame(false);
    Server_Card *self = place(players[0], "Test Taps Self", ZoneNames::TABLE);
    place(players[0], "Test Draw Mine", ZoneNames::TABLE);
    place(players[0], "Test Life You", ZoneNames::TABLE);
    ASSERT_EQ(drawCmd(players[0], 1), Response::RespOk);
    ASSERT_EQ(tapCmd(players[0], self, true), Response::RespOk);
    ASSERT_EQ(lifeCmd(players[0], 3), Response::RespOk);
    EXPECT_TRUE(offers(players[0]).isEmpty());
    EXPECT_TRUE(self->getTapped()) << "manual play still works";
}

} // namespace
