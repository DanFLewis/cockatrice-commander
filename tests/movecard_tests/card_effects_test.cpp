/** @file card_effects_test.cpp
 *  @brief Tests for Command_ResolveCard: the server running a spell's Forge script
 *         (docs/forge-rules.md, step 3). Scripts are made-up cards in Forge syntax.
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
#include <libcockatrice/protocol/pb/command_attach_card.pb.h>
#include <libcockatrice/protocol/pb/command_create_token.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_resolve_card.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_counter.pb.h>
#include <libcockatrice/protocol/pb/command_undo_resolve.pb.h>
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
    {"insight", "Name:Test Insight\nManaCost:2 U\nTypes:Sorcery\nA:SP$ Draw | NumCards$ 2\n"},
    {"bargain", "Name:Test Bargain\nManaCost:1 B\nTypes:Sorcery\n"
                "A:SP$ GainLife | LifeAmount$ 3 | SubAbility$ DBDrain\n"
                "SVar:DBDrain:DB$ LoseLife | Defined$ Player.Opponent | LifeAmount$ 2\n"},
    {"purge", "Name:Test Purge\nManaCost:2 W W\nTypes:Sorcery\nA:SP$ DestroyAll | ValidCards$ Creature\n"},
    {"bolt", "Name:Test Bolt\nManaCost:R\nTypes:Instant\nA:SP$ DealDamage | ValidTgts$ Any | NumDmg$ 3\n"},
    {"bear", "Name:Test Bear\nManaCost:1 G\nTypes:Creature Bear\nPT:2/2\n"},
    {"golem", "Name:Test Golem\nManaCost:4\nTypes:Artifact Creature Golem\nPT:3/3\nK:Indestructible\n"},
    {"sword", "Name:Test Sword\nManaCost:2\nTypes:Artifact Equipment\n"},
    {"forest", "Name:Forest\nTypes:Basic Land Forest\n"},
};

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Insight", "Test Bargain", "Test Purge", "Test Bolt", "Test Bear", "Test Bear",
                             "Test Golem", "Test Sword", "Mystery Card"}) {
        deck.addCard(name, "main");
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

class CardEffectsTest : public ::testing::Test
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
    }

    static Server_CardZone *zone(Server_Player *player, const char *name)
    {
        return player->getZones().value(name, nullptr);
    }

    static int count(Server_Player *player, const char *zoneName, const QString &cardName = {})
    {
        int n = 0;
        for (const Server_Card *card : zone(player, zoneName)->getCards()) {
            n += cardName.isEmpty() || card->getName() == cardName ? 1 : 0;
        }
        return n;
    }

    /// Moves the first card called @p name from wherever it is in hand or library to @p to.
    static Server_Card *put(Server_Player *player, const QString &name, const char *to)
    {
        for (const char *from : {ZoneNames::HAND, ZoneNames::DECK}) {
            const QList<Server_Card *> cards = zone(player, from)->getCards();
            for (int i = 0; i < cards.size(); ++i) {
                Server_Card *card = cards[i];
                if (card->getName() == name) {
                    // Leaving a hidden zone gives the card a new id, so find it by what's new.
                    const QList<Server_Card *> before = zone(player, to)->getCards();
                    CardToMove move;
                    // A hidden zone (the library) addresses cards by position.
                    move.set_card_id(qstrcmp(from, ZoneNames::DECK) == 0 ? i : card->getId());
                    GameEventStorage ges;
                    EXPECT_EQ(player->moveCard(ges, zone(player, from), {&move}, zone(player, to), 0, 0),
                              Response::RespOk);
                    for (Server_Card *moved : zone(player, to)->getCards()) {
                        if (!before.contains(moved)) {
                            return moved;
                        }
                    }
                    ADD_FAILURE() << name.toStdString() << " did not arrive";
                    return nullptr;
                }
            }
        }
        ADD_FAILURE() << "no " << name.toStdString();
        return nullptr;
    }

    static int life(Server_Player *player)
    {
        return player->getCounters().value(Server_Player::LIFE_COUNTER_ID)->getCount();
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
};

TEST_F(CardEffectsTest, RefusedWhenTheGameDoesNotAutomate)
{
    startGame(false);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], put(players[0], "Test Insight", ZoneNames::STACK), ges),
              Response::RespFunctionNotAllowed);
}

TEST_F(CardEffectsTest, RefusedWithoutACardsfolder)
{
    server.hasLibrary = false;
    startGame();
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], put(players[0], "Test Insight", ZoneNames::STACK), ges),
              Response::RespFunctionNotAllowed);
}

TEST_F(CardEffectsTest, OnlyCardsOnYourOwnStackResolve)
{
    startGame();
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], put(players[0], "Test Insight", ZoneNames::HAND), ges), Response::RespNameNotFound);
    EXPECT_EQ(resolve(players[0], put(players[1], "Test Insight", ZoneNames::STACK), ges),
              Response::RespNameNotFound);
}

TEST_F(CardEffectsTest, DrawSpellDrawsAndGoesToTheGraveyard)
{
    startGame();
    Server_Card *spell = put(players[0], "Test Insight", ZoneNames::STACK);
    const int hand = count(players[0], ZoneNames::HAND);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk);
    EXPECT_EQ(count(players[0], ZoneNames::HAND), hand + 2);
    EXPECT_EQ(count(players[0], ZoneNames::STACK), 0);
    EXPECT_EQ(count(players[0], ZoneNames::GRAVE, "Test Insight"), 1);
    const auto resolved = noticesOf(ges, Event_GameLogNotice::CARD_RESOLVED);
    ASSERT_EQ(resolved.size(), 1);
    EXPECT_EQ(resolved.first().card_name(), "Test Insight");
}

TEST_F(CardEffectsTest, SubAbilityChainReachesEveryOpponent)
{
    startGame();
    Server_Card *spell = put(players[0], "Test Bargain", ZoneNames::STACK);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk);
    EXPECT_EQ(life(players[0]), 43);
    EXPECT_EQ(life(players[1]), 38);
    EXPECT_EQ(life(players[2]), 38);
}

TEST_F(CardEffectsTest, DestroyAllSparesIndestructibleAndNonCreatures)
{
    startGame();
    put(players[0], "Test Bear", ZoneNames::TABLE);
    put(players[1], "Test Bear", ZoneNames::TABLE);
    put(players[1], "Test Bear", ZoneNames::TABLE);
    put(players[1], "Test Golem", ZoneNames::TABLE);
    put(players[2], "Forest", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Purge", ZoneNames::STACK);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk);
    EXPECT_EQ(count(players[0], ZoneNames::GRAVE, "Test Bear"), 1);
    EXPECT_EQ(count(players[1], ZoneNames::GRAVE, "Test Bear"), 2);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Golem"), 1);
    EXPECT_EQ(count(players[2], ZoneNames::TABLE, "Forest"), 1);
    EXPECT_EQ(count(players[0], ZoneNames::GRAVE, "Test Purge"), 1);
}

TEST_F(CardEffectsTest, UnknownCardOnTheBattlefieldRefusesAndChangesNothing)
{
    startGame();
    put(players[0], "Test Bear", ZoneNames::TABLE);
    put(players[1], "Mystery Card", ZoneNames::TABLE); // no script, no P/T: can't tell if it's a creature
    Server_Card *spell = put(players[0], "Test Purge", ZoneNames::STACK);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 1);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Purge"), 1);
    const auto refused = noticesOf(ges, Event_GameLogNotice::RESOLVE_REFUSED);
    ASSERT_EQ(refused.size(), 1);
    EXPECT_NE(QString::fromStdString(refused.first().reason()).indexOf("Mystery Card"), -1);
}

TEST_F(CardEffectsTest, TargetedSpellsStayManual)
{
    startGame();
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Bolt"), 1);
    EXPECT_EQ(noticesOf(ges, Event_GameLogNotice::RESOLVE_REFUSED).size(), 1);
}

TEST_F(CardEffectsTest, CardsWithoutAScriptAreRefused)
{
    startGame();
    Server_Card *spell = put(players[0], "Mystery Card", ZoneNames::STACK);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_EQ(count(players[0], ZoneNames::STACK), 1);
}

TEST_F(CardEffectsTest, UndoDrawSpellRestoresLibraryOrderAndReturnsSpellToStack)
{
    startGame();
    Server_Card *spell = put(players[0], "Test Insight", ZoneNames::STACK);
    const QList<Server_Card *> deckBefore = zone(players[0], ZoneNames::DECK)->getCards();
    ASSERT_GE(deckBefore.size(), 2);
    const QString top0 = deckBefore[0]->getName();
    const QString top1 = deckBefore[1]->getName();
    const int handBefore = count(players[0], ZoneNames::HAND);

    GameEventStorage resolveGes;
    ASSERT_EQ(resolve(players[0], spell, resolveGes), Response::RespOk);
    ASSERT_EQ(count(players[0], ZoneNames::HAND), handBefore + 2);
    ASSERT_EQ(count(players[0], ZoneNames::STACK), 0);

    GameEventStorage undoGes;
    ASSERT_EQ(undoResolve(players[0], undoGes), Response::RespOk);
    EXPECT_EQ(count(players[0], ZoneNames::HAND), handBefore);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Insight"), 1);
    EXPECT_EQ(count(players[0], ZoneNames::GRAVE, "Test Insight"), 0);
    const QList<Server_Card *> deckAfter = zone(players[0], ZoneNames::DECK)->getCards();
    ASSERT_GE(deckAfter.size(), 2);
    EXPECT_EQ(deckAfter[0]->getName(), top0);
    EXPECT_EQ(deckAfter[1]->getName(), top1);
    const auto undone = noticesOf(undoGes, Event_GameLogNotice::RESOLVE_UNDONE);
    ASSERT_EQ(undone.size(), 1);
    EXPECT_EQ(undone.first().card_name(), "Test Insight");
}

TEST_F(CardEffectsTest, UndoSubAbilityLifeDrainRestoresAllPlayersLife)
{
    startGame();
    Server_Card *spell = put(players[0], "Test Bargain", ZoneNames::STACK);
    GameEventStorage resolveGes;
    ASSERT_EQ(resolve(players[0], spell, resolveGes), Response::RespOk);
    ASSERT_EQ(life(players[0]), 43);
    ASSERT_EQ(life(players[1]), 38);
    ASSERT_EQ(life(players[2]), 38);

    GameEventStorage undoGes;
    ASSERT_EQ(undoResolve(players[0], undoGes), Response::RespOk);
    EXPECT_EQ(life(players[0]), 40);
    EXPECT_EQ(life(players[1]), 40);
    EXPECT_EQ(life(players[2]), 40);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Bargain"), 1);
}

TEST_F(CardEffectsTest, UndoDestroyAllRestoresPermanentsCoordsCountersTokensAndAttachments)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *sword = put(players[1], "Test Sword", ZoneNames::TABLE);
    ASSERT_NE(bear, nullptr);
    ASSERT_NE(sword, nullptr);

    ResponseContainer rc(0);
    GameEventStorage setupGes;
    // Tap the bear, give it +1/+1 counters, and attach the equipment to it.
    players[1]->setCardAttrHelper(setupGes, players[1]->getPlayerId(), ZoneNames::TABLE, bear->getId(), AttrTapped,
                                  QStringLiteral("1"));
    Command_SetCardCounter counterCmd;
    counterCmd.set_zone(ZoneNames::TABLE);
    counterCmd.set_card_id(bear->getId());
    counterCmd.set_counter_id(0);
    counterCmd.set_counter_value(3);
    ASSERT_EQ(players[1]->cmdSetCardCounter(counterCmd, rc, setupGes), Response::RespOk);

    Command_AttachCard attachCmd;
    attachCmd.set_start_zone(ZoneNames::TABLE);
    attachCmd.set_card_id(sword->getId());
    attachCmd.set_target_player_id(players[1]->getPlayerId());
    attachCmd.set_target_zone(ZoneNames::TABLE);
    attachCmd.set_target_card_id(bear->getId());
    ASSERT_EQ(players[1]->cmdAttachCard(attachCmd, rc, setupGes), Response::RespOk);

    // Also create a creature token that disappears on zone change.
    Command_CreateToken tokenCmd;
    tokenCmd.set_zone(ZoneNames::TABLE);
    tokenCmd.set_card_name("Soldier");
    tokenCmd.set_pt("1/1");
    tokenCmd.set_destroy_on_zone_change(true);
    tokenCmd.set_x(2);
    tokenCmd.set_y(1);
    ASSERT_EQ(players[1]->cmdCreateToken(tokenCmd, rc, setupGes), Response::RespOk);
    ASSERT_EQ(count(players[1], ZoneNames::TABLE, "Soldier"), 1);

    const int bearY = bear->getY();

    Server_Card *spell = put(players[0], "Test Purge", ZoneNames::STACK);
    GameEventStorage resolveGes;
    ASSERT_EQ(resolve(players[0], spell, resolveGes), Response::RespOk);
    ASSERT_EQ(count(players[1], ZoneNames::GRAVE, "Test Bear"), 1);
    ASSERT_EQ(count(players[1], ZoneNames::TABLE, "Soldier"), 0);
    ASSERT_EQ(sword->getParentCard(), nullptr);

    GameEventStorage undoGes;
    ASSERT_EQ(undoResolve(players[0], undoGes), Response::RespOk);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Purge"), 1);
    Server_Card *restoredBear = zone(players[1], ZoneNames::TABLE)->getCard(bear->getId());
    ASSERT_NE(restoredBear, nullptr);
    EXPECT_EQ(restoredBear->getY(), bearY);
    EXPECT_TRUE(restoredBear->getTapped());
    EXPECT_EQ(restoredBear->getCounter(0), 3);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Soldier"), 1);
    EXPECT_EQ(sword->getParentCard(), restoredBear);
}

TEST_F(CardEffectsTest, UndoRefusesAtomicallyWhenAffectedCardMoved)
{
    startGame();
    Server_Card *spell = put(players[0], "Test Bargain", ZoneNames::STACK);
    GameEventStorage resolveGes;
    ASSERT_EQ(resolve(players[0], spell, resolveGes), Response::RespOk);
    ASSERT_EQ(life(players[0]), 43);

    // Move the resolved spell from graveyard to exile before trying to undo.
    CardToMove exileMove;
    exileMove.set_card_id(spell->getId());
    GameEventStorage exileGes;
    ASSERT_EQ(players[0]->moveCard(exileGes, zone(players[0], ZoneNames::GRAVE), {&exileMove},
                                   zone(players[0], ZoneNames::EXILE), 0, 0),
              Response::RespOk);

    GameEventStorage undoGes;
    EXPECT_EQ(undoResolve(players[0], undoGes), Response::RespContextError);
    // Nothing changed: life totals stay at their post-resolve values.
    EXPECT_EQ(life(players[0]), 43);
    EXPECT_EQ(life(players[1]), 38);
    EXPECT_EQ(noticesOf(undoGes, Event_GameLogNotice::UNDO_RESOLVE_FAILED).size(), 1);
}

TEST_F(CardEffectsTest, UndoRefusedForNonCasterNonJudgeAndWhenNothingPending)
{
    startGame();
    GameEventStorage emptyGes;
    EXPECT_EQ(undoResolve(players[0], emptyGes), Response::RespContextError);
    EXPECT_EQ(noticesOf(emptyGes, Event_GameLogNotice::UNDO_RESOLVE_FAILED).size(), 1);

    Server_Card *spell = put(players[0], "Test Bargain", ZoneNames::STACK);
    GameEventStorage resolveGes;
    ASSERT_EQ(resolve(players[0], spell, resolveGes), Response::RespOk);

    GameEventStorage oppGes;
    EXPECT_EQ(undoResolve(players[1], oppGes), Response::RespFunctionNotAllowed);
    EXPECT_EQ(noticesOf(oppGes, Event_GameLogNotice::UNDO_RESOLVE_FAILED).size(), 1);
    EXPECT_EQ(life(players[0]), 43);
}

} // namespace
