/** @file combat_test.cpp
 *  @brief Tests for combat slice S1: Command_DeclareAttacker, Command_ConfirmCombat, the combat state's
 *         pruning hooks and its snapshot on reconnect. Scripts are made-up cards in Forge syntax.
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
#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/command_confirm_combat.pb.h>
#include <libcockatrice/protocol/pb/command_declare_attacker.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_attr.pb.h>
#include <libcockatrice/protocol/pb/event_combat_changed.pb.h>
#include <libcockatrice/protocol/pb/event_game_state_changed.pb.h>
#include <libcockatrice/protocol/pb/event_game_joined.pb.h>
#include <libcockatrice/protocol/pb/command_create_arrow.pb.h>
#include <libcockatrice/protocol/pb/command_create_token.pb.h>
#include <libcockatrice/protocol/pb/command_concede.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_resolve_card.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_counter.pb.h>
#include <libcockatrice/protocol/pb/command_undo_resolve.pb.h>
#include <libcockatrice/protocol/pb/event_delete_arrow.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/game_event_container.pb.h>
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
    bool hasLibrary = true;
    const rules::CardScriptLibrary *getCardScriptLibrary() const override
    {
        return hasLibrary ? &library : nullptr;
    }
};

const char *kScripts[][2] = {
    {"bear", "Name:Test Bear\nManaCost:1 G\nTypes:Creature Bear\nPT:2/2\n"},
    {"wall", "Name:Test Wall\nManaCost:1 W\nTypes:Creature Wall\nPT:0/4\nK:Defender\n"},
    {"knight", "Name:Test Knight\nManaCost:2 W\nTypes:Creature Knight\nPT:2/2\nK:Vigilance\n"},
    {"walker", "Name:Test Walker\nManaCost:3 U\nTypes:Legendary Planeswalker Tester\nLoyalty:4\n"},
    {"forest", "Name:Forest\nTypes:Basic Land Forest\n"},
};

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Bear", "Test Bear", "Test Wall", "Test Knight", "Test Walker"}) {
        deck.addCard(name, "main");
    }
    for (int i = 0; i < 20; ++i) {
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

QList<Event_CombatChanged> combatEventsOf(const GameEventStorage &ges)
{
    QList<Event_CombatChanged> result;
    for (const auto *item : ges.getGameEventList()) {
        if (item->getGameEvent().HasExtension(Event_CombatChanged::ext)) {
            result.append(item->getGameEvent().GetExtension(Event_CombatChanged::ext));
        }
    }
    return result;
}

constexpr int kDeclareAttackers = 5;
constexpr int kMain1 = 3;
constexpr int kMain2 = 9;

class CombatTest : public ::testing::Test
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
        ASSERT_EQ(game->getActivePlayer(), 0);
    }

    static Server_CardZone *zone(Server_Player *player, const char *name)
    {
        return player->getZones().value(name, nullptr);
    }

    /// Moves the first card called @p name from hand or library to the battlefield.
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

    static Response::ResponseCode declare(Server_Player *player,
                                          const Server_Card *card,
                                          int defenderPlayer,
                                          GameEventStorage &ges,
                                          int defenderCard = -1,
                                          bool force = false,
                                          bool remove = false)
    {
        Command_DeclareAttacker cmd;
        cmd.set_card_id(card->getId());
        cmd.set_defender_player_id(defenderPlayer);
        cmd.set_defender_card_id(defenderCard);
        cmd.set_force(force);
        cmd.set_remove(remove);
        ResponseContainer rc(0);
        return player->cmdDeclareAttacker(cmd, rc, ges);
    }

    static Response::ResponseCode confirm(Server_Player *player, GameEventStorage &ges, bool unconfirm = false)
    {
        Command_ConfirmCombat cmd;
        cmd.set_step(Command_ConfirmCombat::ATTACKERS);
        cmd.set_unconfirm(unconfirm);
        ResponseContainer rc(0);
        return player->cmdConfirmCombat(cmd, rc, ges);
    }

    /// Declares @p card against player 1 and expects it to work.
    void declareOk(Server_Card *card, int defender = 1, int defenderCard = -1)
    {
        GameEventStorage ges;
        ASSERT_EQ(declare(players[0], card, defender, ges, defenderCard), Response::RespOk);
    }

    int attackCount() const
    {
        return game->getCombat().getAttacks().size();
    }
};

TEST_F(CombatTest, RefusedWhenTheGameDoesNotAutomate)
{
    startGame(false);
    Server_Card *bear = put(players[0], "Test Bear");
    game->setActivePhase(kDeclareAttackers);
    GameEventStorage ges;
    EXPECT_EQ(declare(players[0], bear, 1, ges), Response::RespFunctionNotAllowed);
    EXPECT_EQ(confirm(players[0], ges), Response::RespFunctionNotAllowed);
    EXPECT_EQ(attackCount(), 0);
}

TEST_F(CombatTest, DeclaringSetsAttackingAndTheCombatState)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    game->setActivePhase(kDeclareAttackers);
    GameEventStorage ges;
    ASSERT_EQ(declare(players[0], bear, 1, ges), Response::RespOk);
    EXPECT_TRUE(bear->getAttacking());
    ASSERT_EQ(attackCount(), 1);
    const CombatAttack &attack = game->getCombat().getAttacks().first();
    EXPECT_EQ(attack.attackerPlayerId, 0);
    EXPECT_EQ(attack.attackerCardId, bear->getId());
    EXPECT_EQ(attack.defenderPlayerId, 1);
    EXPECT_EQ(attack.defenderCardId, -1);
    const auto changed = combatEventsOf(ges);
    ASSERT_EQ(changed.size(), 1);
    ASSERT_EQ(changed.first().combat().attack_size(), 1);
    EXPECT_EQ(changed.first().combat().attack(0).defender_player_id(), 1);
    EXPECT_FALSE(changed.first().combat().attackers_confirmed());
}

TEST_F(CombatTest, RefusalsAreNoticesThatChangeNothing)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    Server_Card *wall = put(players[0], "Test Wall");
    Server_Card *land = put(players[0], "Forest");
    Server_Card *theirBear = put(players[1], "Test Bear");
    Server_Card *theirWalker = put(players[1], "Test Walker");
    Server_Card *tapped = put(players[0], "Test Bear");
    GameEventStorage tapEges;
    players[0]->setCardAttrHelper(tapEges, 0, ZoneNames::TABLE, tapped->getId(), AttrTapped, "1");

    // Wrong step
    game->setActivePhase(kMain1);
    GameEventStorage ges;
    EXPECT_EQ(declare(players[0], bear, 1, ges), Response::RespContextError);
    EXPECT_EQ(noticesOf(ges, Event_GameLogNotice::COMBAT_REFUSED).size(), 1);
    EXPECT_FALSE(bear->getAttacking());
    EXPECT_TRUE(combatEventsOf(ges).isEmpty());

    game->setActivePhase(kDeclareAttackers);
    for (const Server_Card *refused : {wall, land, tapped}) {
        GameEventStorage g;
        EXPECT_EQ(declare(players[0], refused, 1, g), Response::RespContextError) << refused->getName().toStdString();
        EXPECT_EQ(noticesOf(g, Event_GameLogNotice::COMBAT_REFUSED).size(), 1);
        EXPECT_FALSE(refused->getAttacking());
    }
    {
        // Not the active player, a creature that isn't yours, yourself, a plain creature as the target
        GameEventStorage g;
        EXPECT_EQ(declare(players[1], theirBear, 0, g), Response::RespContextError);
        EXPECT_EQ(declare(players[0], bear, 0, g), Response::RespContextError);
        EXPECT_EQ(declare(players[0], bear, 1, g, theirBear->getId()), Response::RespContextError);
        EXPECT_EQ(declare(players[0], bear, 1, g, 9999, true), Response::RespContextError);
        EXPECT_EQ(declare(players[0], bear, 7, g, -1, true), Response::RespContextError);
        EXPECT_EQ(noticesOf(g, Event_GameLogNotice::COMBAT_REFUSED).size(), 5);
    }
    EXPECT_FALSE(bear->getAttacking());
    EXPECT_FALSE(theirBear->getAttacking());
    EXPECT_EQ(attackCount(), 0);
    EXPECT_FALSE(game->getCombat().isActive());
    Q_UNUSED(theirWalker);
}

TEST_F(CombatTest, ForceDeclaresWhenACheckFails)
{
    startGame();
    Server_Card *wall = put(players[0], "Test Wall");
    game->setActivePhase(kMain1);
    GameEventStorage ges;
    EXPECT_EQ(declare(players[0], wall, 2, ges, -1, true), Response::RespOk);
    EXPECT_TRUE(wall->getAttacking());
    EXPECT_EQ(attackCount(), 1);
    EXPECT_TRUE(noticesOf(ges, Event_GameLogNotice::COMBAT_REFUSED).isEmpty());
}

TEST_F(CombatTest, PlaneswalkerCanBeAttackedAndRetargeted)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    Server_Card *walker = put(players[1], "Test Walker");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear, 1, walker->getId());
    ASSERT_EQ(attackCount(), 1);
    EXPECT_EQ(game->getCombat().getAttacks().first().defenderCardId, walker->getId());
    declareOk(bear, 2); // declaring again retargets
    ASSERT_EQ(attackCount(), 1);
    EXPECT_EQ(game->getCombat().getAttacks().first().defenderPlayerId, 2);
    EXPECT_EQ(game->getCombat().getAttacks().first().defenderCardId, -1);
}

TEST_F(CombatTest, RemoveTakesTheCreatureOutOfCombat)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear);
    GameEventStorage ges;
    ASSERT_EQ(declare(players[0], bear, -1, ges, -1, false, true), Response::RespOk);
    EXPECT_FALSE(bear->getAttacking());
    EXPECT_EQ(attackCount(), 0);
    EXPECT_EQ(combatEventsOf(ges).size(), 1);
}

TEST_F(CombatTest, ConfirmTapsAllButVigilanceAndUnconfirmUntaps)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    Server_Card *knight = put(players[0], "Test Knight");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear);
    declareOk(knight, 2);

    GameEventStorage ges;
    ASSERT_EQ(confirm(players[0], ges), Response::RespOk);
    EXPECT_TRUE(bear->getTapped());
    EXPECT_FALSE(knight->getTapped());
    EXPECT_TRUE(game->getCombat().getAttackersConfirmed());
    ASSERT_EQ(combatEventsOf(ges).size(), 1);
    EXPECT_TRUE(combatEventsOf(ges).first().combat().attackers_confirmed());

    // Locked: the declaration can't change until it is unconfirmed
    GameEventStorage locked;
    EXPECT_EQ(declare(players[0], bear, 1, locked, -1, false, true), Response::RespContextError);
    EXPECT_EQ(noticesOf(locked, Event_GameLogNotice::COMBAT_REFUSED).size(), 1);
    EXPECT_EQ(attackCount(), 2);
    GameEventStorage again;
    EXPECT_EQ(confirm(players[0], again), Response::RespContextError);

    GameEventStorage undo;
    ASSERT_EQ(confirm(players[0], undo, true), Response::RespOk);
    EXPECT_FALSE(bear->getTapped());
    EXPECT_FALSE(game->getCombat().getAttackersConfirmed());
    EXPECT_EQ(attackCount(), 2);
}

TEST_F(CombatTest, OnlyTheActivePlayerConfirms)
{
    startGame();
    put(players[0], "Test Bear");
    game->setActivePhase(kDeclareAttackers);
    GameEventStorage ges;
    EXPECT_EQ(confirm(players[1], ges), Response::RespContextError);
    EXPECT_EQ(noticesOf(ges, Event_GameLogNotice::COMBAT_REFUSED).size(), 1);
    EXPECT_FALSE(game->getCombat().getAttackersConfirmed());
}

TEST_F(CombatTest, UntappingByHandStillWorksAfterConfirm)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear);
    GameEventStorage ges;
    ASSERT_EQ(confirm(players[0], ges), Response::RespOk);
    GameEventStorage hand;
    EXPECT_EQ(players[0]->setCardAttrHelper(hand, 0, ZoneNames::TABLE, bear->getId(), AttrTapped, "0"),
              Response::RespOk);
    EXPECT_FALSE(bear->getTapped());
}

TEST_F(CombatTest, SettingAttackingOffByHandTakesTheCreatureOutOfCombat)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear);
    GameEventStorage ges;
    ASSERT_EQ(players[0]->setCardAttrHelper(ges, 0, ZoneNames::TABLE, bear->getId(), AttrAttacking, "0"),
              Response::RespOk);
    EXPECT_EQ(attackCount(), 0);
    EXPECT_EQ(combatEventsOf(ges).size(), 1);
}

TEST_F(CombatTest, AttackingByHandWorksWithoutCombatState)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    game->setActivePhase(kMain1);
    GameEventStorage ges;
    ASSERT_EQ(players[0]->setCardAttrHelper(ges, 0, ZoneNames::TABLE, bear->getId(), AttrAttacking, "1"),
              Response::RespOk);
    EXPECT_TRUE(bear->getAttacking());
    EXPECT_FALSE(game->getCombat().isActive());
    EXPECT_TRUE(combatEventsOf(ges).isEmpty());
}

TEST_F(CombatTest, LeavingTheBattlefieldLeavesCombat)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    Server_Card *other = put(players[0], "Test Bear");
    Server_Card *walker = put(players[1], "Test Walker");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear);
    declareOk(other, 1, walker->getId());
    ASSERT_EQ(attackCount(), 2);

    GameEventStorage ges;
    CardToMove move;
    move.set_card_id(bear->getId());
    ASSERT_EQ(players[0]->moveCard(ges, zone(players[0], ZoneNames::TABLE), {&move}, zone(players[0], ZoneNames::GRAVE),
                                   0, 0),
              Response::RespOk);
    EXPECT_EQ(attackCount(), 1);
    EXPECT_FALSE(combatEventsOf(ges).isEmpty());

    // An attacked planeswalker that leaves drops the attack on it; the creature stops attacking.
    GameEventStorage ges2;
    CardToMove walkerMove;
    walkerMove.set_card_id(walker->getId());
    ASSERT_EQ(players[1]->moveCard(ges2, zone(players[1], ZoneNames::TABLE), {&walkerMove},
                                   zone(players[1], ZoneNames::GRAVE), 0, 0),
              Response::RespOk);
    EXPECT_EQ(attackCount(), 0);
    EXPECT_FALSE(other->getAttacking());
}

TEST_F(CombatTest, AttackerKeepsNoAttackingFlagWhenItsPlaneswalkerLeaves)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    Server_Card *walker = put(players[1], "Test Walker");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear, 1, walker->getId());
    GameEventStorage ges;
    CardToMove move;
    move.set_card_id(walker->getId());
    ASSERT_EQ(players[1]->moveCard(ges, zone(players[1], ZoneNames::TABLE), {&move}, zone(players[1], ZoneNames::GRAVE),
                                   0, 0),
              Response::RespOk);
    EXPECT_EQ(attackCount(), 0);
    EXPECT_FALSE(bear->getAttacking());
}

TEST_F(CombatTest, AttackerKeepsNoAttackingFlagWhenItsDefenderConcedes)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear, 1);
    GameEventStorage ges;
    Command_Concede cmd;
    ResponseContainer rc(0);
    ASSERT_EQ(players[1]->cmdConcede(cmd, rc, ges), Response::RespOk);
    EXPECT_EQ(attackCount(), 0);
    EXPECT_FALSE(bear->getAttacking());
}

TEST_F(CombatTest, ResetClearsEveryAttackingFlagOnTheTable)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    Server_Card *byHand = put(players[2], "Test Bear");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear, 1);
    GameEventStorage hand;
    ASSERT_EQ(players[2]->setCardAttrHelper(hand, 2, ZoneNames::TABLE, byHand->getId(), AttrAttacking, "1"),
              Response::RespOk);
    game->setActivePhase(kMain2);
    EXPECT_FALSE(bear->getAttacking());
    EXPECT_FALSE(byHand->getAttacking());
}

TEST_F(CombatTest, LeavingTheCombatPhasesClearsTheCombat)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear);
    GameEventStorage ges;
    ASSERT_EQ(confirm(players[0], ges), Response::RespOk);
    game->setActivePhase(kMain2);
    EXPECT_FALSE(game->getCombat().isActive());
    EXPECT_FALSE(bear->getAttacking());
}

TEST_F(CombatTest, ChangingTheTurnClearsTheCombat)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear);
    game->nextTurn();
    EXPECT_FALSE(game->getCombat().isActive());
    EXPECT_FALSE(bear->getAttacking());
}

TEST_F(CombatTest, ADefenderWhoConcedesDropsOutOfTheCombat)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    Server_Card *knight = put(players[0], "Test Knight");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear, 1);
    declareOk(knight, 2);
    GameEventStorage ges;
    Command_Concede cmd;
    ResponseContainer rc(0);
    ASSERT_EQ(players[1]->cmdConcede(cmd, rc, ges), Response::RespOk);
    ASSERT_EQ(attackCount(), 1);
    EXPECT_EQ(game->getCombat().getAttacks().first().defenderPlayerId, 2);
    // and a conceded player can't be attacked
    GameEventStorage g;
    EXPECT_EQ(declare(players[0], bear, 1, g), Response::RespContextError);
}

TEST_F(CombatTest, ReconnectCarriesTheCombat)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear");
    Server_Card *walker = put(players[1], "Test Walker");
    game->setActivePhase(kDeclareAttackers);
    declareOk(bear, 1, walker->getId());
    GameEventStorage ges;
    ASSERT_EQ(confirm(players[0], ges), Response::RespOk);

    ResponseContainer rc(1);
    game->createGameJoinedEvent(players[2], rc, true);
    bool sawState = false;
    for (const auto &item : rc.getPostResponseQueue()) {
        if (item.first != ServerMessage::GAME_EVENT_CONTAINER) {
            continue;
        }
        const auto *gec = static_cast<const GameEventContainer *>(item.second);
        for (int i = 0; i < gec->event_list_size(); ++i) {
            if (!gec->event_list(i).HasExtension(Event_GameStateChanged::ext)) {
                continue;
            }
            const auto &state = gec->event_list(i).GetExtension(Event_GameStateChanged::ext);
            sawState = true;
            ASSERT_TRUE(state.has_combat());
            ASSERT_EQ(state.combat().attack_size(), 1);
            EXPECT_EQ(state.combat().attack(0).attacker_card_id(), bear->getId());
            EXPECT_EQ(state.combat().attack(0).defender_card_id(), walker->getId());
            EXPECT_TRUE(state.combat().attackers_confirmed());
        }
    }
    EXPECT_TRUE(sawState);
}

} // namespace
