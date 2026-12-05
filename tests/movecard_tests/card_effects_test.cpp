/** @file card_effects_test.cpp
 *  @brief Tests for Command_ResolveCard: the server running a spell's Forge script
 *         (docs/forge-rules.md, steps 3 and 5). Scripts are made-up cards in Forge syntax.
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
#include <libcockatrice/protocol/pb/command_create_arrow.pb.h>
#include <libcockatrice/protocol/pb/command_create_token.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_resolve_card.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_attr.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_counter.pb.h>
#include <libcockatrice/protocol/pb/command_undo_resolve.pb.h>
#include <libcockatrice/protocol/pb/event_delete_arrow.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/event_move_card.pb.h>
#include <libcockatrice/protocol/pb/event_set_card_attr.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_card.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_player.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_zone.pb.h>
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
    {"smite", "Name:Test Smite\nManaCost:1 B\nTypes:Instant\nA:SP$ Destroy | ValidTgts$ Creature\n"},
    {"banish", "Name:Test Banish\nManaCost:1 W\nTypes:Instant\n"
               "A:SP$ ChangeZone | Origin$ Battlefield | Destination$ Exile | ValidTgts$ Creature.OppCtrl\n"},
    {"recall", "Name:Test Recall\nManaCost:U\nTypes:Instant\n"
               "A:SP$ ChangeZone | Origin$ Battlefield | Destination$ Hand | ValidTgts$ Permanent\n"},
    {"bury", "Name:Test Bury\nManaCost:2 U\nTypes:Instant\n"
             "A:SP$ ChangeZone | Origin$ Battlefield | Destination$ Library | LibraryPosition$ -1 | "
             "ValidTgts$ Creature\n"},
    {"tuck", "Name:Test Tuck\nManaCost:2 U\nTypes:Instant\n"
             "A:SP$ ChangeZone | Origin$ Battlefield | Destination$ Library | ValidTgts$ Creature\n"},
    {"jab", "Name:Test Jab\nManaCost:R\nTypes:Instant\nA:SP$ DealDamage | ValidTgts$ Opponent | NumDmg$ 2\n"},
    {"wardbear", "Name:Test Ward Bear\nManaCost:1 G\nTypes:Creature Bear\nPT:2/2\nK:Hexproof\n"},
    {"mantle", "Name:Test Mantle\nManaCost:2 W\nTypes:Enchantment\n"
               "R:Event$ DamageDone | ActiveZones$ Battlefield | ValidTarget$ Player | Prevent$ True\n"},
    {"maybe", "Name:Test Maybe\nManaCost:B\nTypes:Instant\n"
              "A:SP$ Destroy | ValidTgts$ Creature | TargetMin$ 0 | TargetMax$ 1\n"},
    {"blast", "Name:Test Blast\nManaCost:R\nTypes:Instant\nA:SP$ DealDamage | ValidTgts$ Creature | NumDmg$ 3\n"},
    {"titan", "Name:Test Titan\nManaCost:5\nTypes:Creature Giant\nPT:4/4\n"},
    {"phoenix", "Name:Test Phoenix\nManaCost:1 R\nTypes:Creature Bird\nPT:1/1\nA:AB$ Regenerate | Cost$ R\n"},
    {"wisp", "Name:Test Wisp\nManaCost:2\nTypes:Creature Spirit\nPT:*/*\n"},
    {"walker", "Name:Test Walker\nManaCost:3 U\nTypes:Legendary Planeswalker Tester\nLoyalty:4\n"},
    {"siege", "Name:Test Siege\nManaCost:2 R\nTypes:Battle Siege\nDefense:5\n"},
    {"leech", "Name:Test Leech\nManaCost:R\nTypes:Instant\nK:Lifelink\nA:SP$ DealDamage | ValidTgts$ Creature | NumDmg$ 3\n"},
    {"fang", "Name:Test Fang\nManaCost:R\nTypes:Instant\nK:Deathtouch\nA:SP$ DealDamage | ValidTgts$ Creature | NumDmg$ 1\n"},
    {"sweep", "Name:Test Sweep\nManaCost:2 R\nTypes:Sorcery\nA:SP$ DamageAll | ValidCards$ Creature | ValidPlayers$ Player | NumDmg$ 2\n"},
    {"scorch", "Name:Test Scorch\nManaCost:R\nTypes:Sorcery\nA:SP$ DamageAll | ValidCards$ Creature.OppCtrl | NumDmg$ 1\n"},
    {"pinch", "Name:Test Pinch\nManaCost:R\nTypes:Sorcery\nA:SP$ DealDamage | Defined$ Player.Opponent | NumDmg$ 2\n"},
    {"zap", "Name:Test Zap\nManaCost:R\nTypes:Instant\nA:SP$ DealDamage | ValidTgts$ Any | NumDmg$ 1\n"},
};

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Insight", "Test Bargain", "Test Purge", "Test Bolt", "Test Bear", "Test Bear",
                             "Test Golem", "Test Sword", "Mystery Card", "Test Smite", "Test Banish", "Test Recall",
                             "Test Bury", "Test Tuck", "Test Jab", "Test Ward Bear", "Test Mantle", "Test Maybe",
                             "Test Blast", "Test Titan", "Test Phoenix", "Test Wisp", "Test Walker", "Test Siege",
                             "Test Leech", "Test Fang", "Test Sweep", "Test Scorch", "Test Pinch", "Test Zap", "Test Bolt", "Test Bolt", "Test Bolt", "Test Zap", "Test Siege"}) {
        deck.addCard(name, "main");
    }
    for (int i = 0; i < 10; ++i) {
        deck.addCard("Forest", "main");
    }
    return deck.writeToString_Native().toStdString();
}

int arrowsDeleted(const GameEventStorage &ges)
{
    int n = 0;
    for (const auto *item : ges.getGameEventList()) {
        n += item->getGameEvent().HasExtension(Event_DeleteArrow::ext) ? 1 : 0;
    }
    return n;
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

QString refusalOf(const GameEventStorage &ges)
{
    const QList<Event_GameLogNotice> refused = noticesOf(ges, Event_GameLogNotice::RESOLVE_REFUSED);
    return refused.isEmpty() ? QString() : QString::fromStdString(refused.first().reason());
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

    /// @p player draws an arrow from @p spell on a stack to @p target, a card or a player.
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

    /// Moves @p card from @p from's battlefield to @p to's, which leaves "Owner: <from>" in its annotation.
    static void steal(Server_Player *from, Server_Card *card, Server_Player *to)
    {
        CardToMove move;
        move.set_card_id(card->getId());
        GameEventStorage ges;
        ASSERT_EQ(from->moveCard(ges, zone(from, ZoneNames::TABLE), {&move}, zone(to, ZoneNames::TABLE), 0, 0),
                  Response::RespOk);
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

TEST_F(CardEffectsTest, DestroyedStolenCreatureGoesToItsOwnersGraveyard)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    ASSERT_NE(bear, nullptr);
    // B's bear moves onto A's battlefield, which leaves "Owner: B" in its annotation.
    CardToMove steal;
    steal.set_card_id(bear->getId());
    GameEventStorage stealGes;
    ASSERT_EQ(players[1]->moveCard(stealGes, zone(players[1], ZoneNames::TABLE), {&steal},
                                   zone(players[0], ZoneNames::TABLE), 0, 0),
              Response::RespOk);
    ASSERT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 1);
    ASSERT_TRUE(bear->getAnnotation().startsWith("Owner: B"));

    Server_Card *spell = put(players[0], "Test Purge", ZoneNames::STACK);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk);
    EXPECT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 0);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 0);
    EXPECT_EQ(count(players[0], ZoneNames::GRAVE, "Test Bear"), 0);
    EXPECT_EQ(count(players[1], ZoneNames::GRAVE, "Test Bear"), 1);
    EXPECT_TRUE(bear->getAnnotation().isEmpty()); // back with its owner, so the owner line is gone
}

TEST_F(CardEffectsTest, UnknownOwnerRefusesAndChangesNothing)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear", ZoneNames::TABLE);
    ASSERT_NE(bear, nullptr);
    bear->setAnnotation("Owner: Nobody Here");
    Server_Card *spell = put(players[0], "Test Purge", ZoneNames::STACK);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 1);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Purge"), 1);
}

TEST_F(CardEffectsTest, CardOfAPlayerWhoLeftRefusesAndChangesNothing)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear", ZoneNames::TABLE);
    ASSERT_NE(bear, nullptr);
    bear->setAnnotation("Owner: B");
    players[1]->setConceded(true);
    Server_Card *spell = put(players[0], "Test Purge", ZoneNames::STACK);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 1);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Purge"), 1);
}

TEST_F(CardEffectsTest, StolenCreatureWithAnAttachmentRefusesAndChangesNothing)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear", ZoneNames::TABLE);
    Server_Card *golem = put(players[0], "Test Golem", ZoneNames::TABLE);
    ASSERT_NE(bear, nullptr);
    ASSERT_NE(golem, nullptr);
    bear->setAnnotation("Owner: B");
    golem->setParentCard(bear);
    Server_Card *spell = put(players[0], "Test Purge", ZoneNames::STACK);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 1);
    EXPECT_EQ(count(players[1], ZoneNames::GRAVE, "Test Bear"), 0);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Purge"), 1);
    golem->setParentCard(nullptr);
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

TEST_F(CardEffectsTest, TargetedSpellWithoutAnArrowIsRefused)
{
    startGame();
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Bolt"), 1);
    EXPECT_EQ(noticesOf(ges, Event_GameLogNotice::RESOLVE_REFUSED).size(), 1);
    EXPECT_TRUE(refusalOf(ges).contains("draw an arrow")) << refusalOf(ges).toStdString();
    EXPECT_FALSE(refusalOf(ges).contains("no target")) << "only TargetMin$ 0 spells mention having no target";
}

TEST_F(CardEffectsTest, DestroyTargetFromArrow)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 0);
    EXPECT_EQ(count(players[1], ZoneNames::GRAVE, "Test Bear"), 1);
    EXPECT_EQ(count(players[0], ZoneNames::GRAVE, "Test Smite"), 1);
    EXPECT_EQ(arrowsDeleted(ges), 1);
    EXPECT_TRUE(players[0]->getArrows().isEmpty());
}

TEST_F(CardEffectsTest, TwoArrowsAreRefused)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *other = put(players[2], "Test Bear", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    ASSERT_EQ(arrow(players[0], spell, other), Response::RespOk);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("one target")) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 1);
    EXPECT_EQ(count(players[2], ZoneNames::TABLE, "Test Bear"), 1);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Smite"), 1);
}

TEST_F(CardEffectsTest, AnotherPlayersArrowIsNotATarget)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[1], spell, bear), Response::RespOk);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("draw an arrow")) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 1);
}

TEST_F(CardEffectsTest, TargetThatDoesNotMatchIsRefused)
{
    startGame();
    Server_Card *forest = put(players[1], "Forest", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, forest), Response::RespOk);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("not a legal target")) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Forest"), 1);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Smite"), 1);
}

TEST_F(CardEffectsTest, TargetOfUnknownTypeIsRefused)
{
    startGame();
    Server_Card *mystery = put(players[1], "Mystery Card", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, mystery), Response::RespOk);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("can't tell")) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Mystery Card"), 1);
}

TEST_F(CardEffectsTest, OpponentsCreatureSpellAtYourOwnIsRefused)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Banish", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 1);
}

TEST_F(CardEffectsTest, IndestructibleTargetSurvivesAndTheSpellResolves)
{
    startGame();
    Server_Card *golem = put(players[1], "Test Golem", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, golem), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Golem"), 1);
    EXPECT_EQ(count(players[0], ZoneNames::GRAVE, "Test Smite"), 1);
    EXPECT_EQ(arrowsDeleted(ges), 1);
}

TEST_F(CardEffectsTest, DestroyedStolenTargetGoesToItsOwnersGraveyard)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    steal(players[1], bear, players[0]);
    Server_Card *spell = put(players[0], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 0);
    EXPECT_EQ(count(players[0], ZoneNames::GRAVE, "Test Bear"), 0);
    EXPECT_EQ(count(players[1], ZoneNames::GRAVE, "Test Bear"), 1);
}

TEST_F(CardEffectsTest, StolenTargetReturnsToItsOwnersHand)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    steal(players[1], bear, players[0]);
    const int hand = count(players[1], ZoneNames::HAND, "Test Bear");
    Server_Card *spell = put(players[0], "Test Recall", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 0);
    EXPECT_EQ(count(players[0], ZoneNames::HAND, "Test Bear"), 0);
    EXPECT_EQ(count(players[1], ZoneNames::HAND, "Test Bear"), hand + 1);
    EXPECT_TRUE(bear->getAnnotation().isEmpty()); // back with its owner, so the owner line is gone
}

TEST_F(CardEffectsTest, StolenTargetIsExiledToItsOwnersExile)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    steal(players[1], bear, players[2]);
    Server_Card *spell = put(players[0], "Test Banish", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[2], ZoneNames::TABLE, "Test Bear"), 0);
    EXPECT_EQ(count(players[2], ZoneNames::EXILE, "Test Bear"), 0);
    EXPECT_EQ(count(players[1], ZoneNames::EXILE, "Test Bear"), 1);
    EXPECT_TRUE(bear->getAnnotation().isEmpty());
}

TEST_F(CardEffectsTest, TargetGoesToTheBottomOrTopOfTheLibrary)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *bury = put(players[0], "Test Bury", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], bury, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], bury, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(zone(players[1], ZoneNames::DECK)->getCards().last()->getName(), "Test Bear");

    Server_Card *golem = put(players[1], "Test Golem", ZoneNames::TABLE);
    Server_Card *tuck = put(players[0], "Test Tuck", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], tuck, golem), Response::RespOk);
    GameEventStorage ges2;
    ASSERT_EQ(resolve(players[0], tuck, ges2), Response::RespOk) << refusalOf(ges2).toStdString();
    EXPECT_EQ(zone(players[1], ZoneNames::DECK)->getCards().first()->getName(), "Test Golem");
    EXPECT_EQ(count(players[1], ZoneNames::TABLE), 0);
}

TEST_F(CardEffectsTest, StolenAttachedTargetOrUnknownOwnerIsRefused)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear", ZoneNames::TABLE);
    Server_Card *golem = put(players[0], "Test Golem", ZoneNames::TABLE);
    bear->setAnnotation("Owner: B");
    golem->setParentCard(bear);
    Server_Card *spell = put(players[0], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("attached")) << refusalOf(ges).toStdString();
    golem->setParentCard(nullptr);

    bear->setAnnotation("Owner: Nobody Here");
    GameEventStorage ges2;
    EXPECT_EQ(resolve(players[0], spell, ges2), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges2).contains("owner")) << refusalOf(ges2).toStdString();
    EXPECT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 1);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Smite"), 1);
}

TEST_F(CardEffectsTest, DamageToAPlayerLowersTheirLife)
{
    startGame();
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, players[1]), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(life(players[0]), 40);
    EXPECT_EQ(life(players[1]), 37);
    EXPECT_EQ(life(players[2]), 40);
    EXPECT_EQ(count(players[0], ZoneNames::GRAVE, "Test Bolt"), 1);
}

TEST_F(CardEffectsTest, LethalDamageToACreatureDestroysIt)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 0);
    EXPECT_EQ(count(players[1], ZoneNames::GRAVE, "Test Bear"), 1);
    // The damage event comes before the move, so the log reads in order.
    int damageAt = -1;
    int moveAt = -1;
    int i = 0;
    for (const auto *item : ges.getGameEventList()) {
        const GameEvent &event = item->getGameEvent();
        if (event.HasExtension(Event_SetCardAttr::ext) &&
            event.GetExtension(Event_SetCardAttr::ext).attribute() == AttrDamage) {
            damageAt = i;
        }
        if (event.HasExtension(Event_MoveCard::ext)) {
            moveAt = moveAt < 0 ? i : moveAt;
        }
        ++i;
    }
    EXPECT_GE(damageAt, 0);
    EXPECT_LT(damageAt, moveAt);
}

TEST_F(CardEffectsTest, NonLethalDamageIsMarkedAndAddsUp)
{
    startGame();
    Server_Card *titan = put(players[1], "Test Titan", ZoneNames::TABLE);
    Server_Card *first = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], first, titan), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], first, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(titan->getDamage(), 3);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Titan"), 1);
    EXPECT_TRUE(noticesOf(ges, Event_GameLogNotice::LETHAL_DAMAGE).isEmpty());

    Server_Card *second = put(players[0], "Test Blast", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], second, titan), Response::RespOk);
    GameEventStorage ges2;
    ASSERT_EQ(resolve(players[0], second, ges2), Response::RespOk) << refusalOf(ges2).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Titan"), 0);
    EXPECT_EQ(count(players[1], ZoneNames::GRAVE, "Test Titan"), 1);
}

TEST_F(CardEffectsTest, ToughnessComesFromTheDisplayedPT)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    bear->setPT("5/5");
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(bear->getDamage(), 3);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 1);
}

TEST_F(CardEffectsTest, UnknownToughnessIsFlaggedNotDestroyed)
{
    startGame();
    Server_Card *wisp = put(players[1], "Test Wisp", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, wisp), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(wisp->getDamage(), 3);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Wisp"), 1);
    EXPECT_EQ(noticesOf(ges, Event_GameLogNotice::LETHAL_DAMAGE).size(), 1);
}

TEST_F(CardEffectsTest, IndestructibleAndRegeneratingCreaturesKeepTheirDamageAndStay)
{
    startGame();
    Server_Card *golem = put(players[1], "Test Golem", ZoneNames::TABLE);
    Server_Card *phoenix = put(players[1], "Test Phoenix", ZoneNames::TABLE);
    for (Server_Card *target : {golem, phoenix}) {
        Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
        ASSERT_EQ(arrow(players[0], spell, target), Response::RespOk);
        GameEventStorage ges;
        ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
        EXPECT_EQ(target->getDamage(), 3);
        EXPECT_EQ(noticesOf(ges, Event_GameLogNotice::LETHAL_DAMAGE).size(), 1);
    }
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Golem"), 1);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Phoenix"), 1);
}

TEST_F(CardEffectsTest, FaceDownTargetIsATwoByTwo)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Titan", ZoneNames::TABLE);
    bear->setFaceDown(true);
    Server_Card *spell = put(players[0], "Test Zap", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(bear->getDamage(), 1);
    Server_Card *second = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], second, bear), Response::RespOk);
    GameEventStorage ges2;
    ASSERT_EQ(resolve(players[0], second, ges2), Response::RespOk) << refusalOf(ges2).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::TABLE), 0);
    EXPECT_EQ(count(players[1], ZoneNames::GRAVE, "Test Titan"), 1);
}

TEST_F(CardEffectsTest, TokenWithPTTakesDamageAndTokenWithoutRefuses)
{
    startGame();
    ResponseContainer rc(0);
    GameEventStorage setup;
    Command_CreateToken withPT;
    withPT.set_zone(ZoneNames::TABLE);
    withPT.set_card_name("Pebble");
    withPT.set_pt("1/1");
    withPT.set_destroy_on_zone_change(true);
    ASSERT_EQ(players[1]->cmdCreateToken(withPT, rc, setup), Response::RespOk);
    Command_CreateToken plain;
    plain.set_zone(ZoneNames::TABLE);
    plain.set_card_name("Trinket");
    plain.set_destroy_on_zone_change(true);
    ASSERT_EQ(players[1]->cmdCreateToken(plain, rc, setup), Response::RespOk);
    Server_Card *trinket = nullptr;
    for (Server_Card *c : zone(players[1], ZoneNames::TABLE)->getCards()) {
        trinket = c->getName() == "Trinket" ? c : trinket;
    }
    Server_Card *any = put(players[0], "Test Zap", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], any, trinket), Response::RespOk);
    GameEventStorage refused;
    EXPECT_EQ(resolve(players[0], any, refused), Response::RespContextError);
    EXPECT_FALSE(refusalOf(refused).isEmpty());
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Trinket"), 1);
    ASSERT_TRUE(players[0]->deleteArrow(players[0]->getArrows().firstKey()));

    Server_Card *pebble = nullptr;
    for (Server_Card *c : zone(players[1], ZoneNames::TABLE)->getCards()) {
        pebble = c->getName() == "Pebble" ? c : pebble;
    }
    ASSERT_EQ(arrow(players[0], any, pebble), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], any, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Pebble"), 0);
}

TEST_F(CardEffectsTest, NonCreatureTargetOfDamageRefuses)
{
    startGame();
    Server_Card *sword = put(players[1], "Test Sword", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, sword), Response::RespOk);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_FALSE(refusalOf(ges).isEmpty());
    EXPECT_EQ(sword->getDamage(), 0);
}

TEST_F(CardEffectsTest, DamageToAStolenCreatureKillsItInTheOwnersGraveyard)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    steal(players[1], bear, players[2]);
    Server_Card *stolen = zone(players[2], ZoneNames::TABLE)->getCards().first();
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, stolen), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::GRAVE, "Test Bear"), 1);
    EXPECT_EQ(count(players[2], ZoneNames::TABLE, "Test Bear"), 0);
}

TEST_F(CardEffectsTest, DamageToAStolenCreatureWithAttachmentsIsFlaggedAndResolves)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear", ZoneNames::TABLE);
    Server_Card *sword = put(players[0], "Test Sword", ZoneNames::TABLE);
    bear->setAnnotation("Owner: B");
    sword->setParentCard(bear);
    Server_Card *spell = put(players[1], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[1], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[1], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(bear->getDamage(), 3);
    EXPECT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 1);
    EXPECT_EQ(noticesOf(ges, Event_GameLogNotice::LETHAL_DAMAGE).size(), 1);
    sword->setParentCard(nullptr);
}

TEST_F(CardEffectsTest, DamageToAPlaneswalkerRemovesItsOneKindOfCounter)
{
    startGame();
    Server_Card *walker = put(players[1], "Test Walker", ZoneNames::TABLE);
    ASSERT_TRUE(walker->setCounter(5, 4));
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, walker), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(walker->getCounter(5), 1);
    EXPECT_EQ(walker->getDamage(), 0);
    // A second bolt takes the last loyalty; only a notice follows, the walker stays.
    Server_Card *bolt = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], bolt, walker), Response::RespOk);
    GameEventStorage ges2;
    ASSERT_EQ(resolve(players[0], bolt, ges2), Response::RespOk) << refusalOf(ges2).toStdString();
    EXPECT_EQ(walker->getCounter(5), 0);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Walker"), 1);
    EXPECT_EQ(noticesOf(ges2, Event_GameLogNotice::LOYALTY_ZERO).size(), 1);
}

TEST_F(CardEffectsTest, PlaneswalkerAndBattleWithoutExactlyOneCounterKindRefuse)
{
    startGame();
    Server_Card *walker = put(players[1], "Test Walker", ZoneNames::TABLE);
    Server_Card *siege = put(players[1], "Test Siege", ZoneNames::TABLE);
    ASSERT_TRUE(siege->setCounter(1, 2));
    ASSERT_TRUE(siege->setCounter(2, 2));
    for (Server_Card *target : {walker, siege}) {
        Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
        ASSERT_EQ(arrow(players[0], spell, target), Response::RespOk);
        GameEventStorage ges;
        EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
        EXPECT_TRUE(refusalOf(ges).contains("counter")) << refusalOf(ges).toStdString();
        ASSERT_TRUE(players[0]->deleteArrow(players[0]->getArrows().firstKey()));
    }
    Server_Card *battle = put(players[1], "Test Siege", ZoneNames::TABLE);
    ASSERT_TRUE(battle->setCounter(3, 5));
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, battle), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(battle->getCounter(3), 2);
}

TEST_F(CardEffectsTest, DamageAllHitsEveryCreatureAndPlayer)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *titan = put(players[2], "Test Titan", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Sweep", ZoneNames::STACK);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::GRAVE, "Test Bear"), 1);
    EXPECT_EQ(titan->getDamage(), 2);
    for (Server_Player *p : players) {
        EXPECT_EQ(life(p), 38);
    }
    (void)bear;
}

TEST_F(CardEffectsTest, DamageAllWithOpponentsFilterSparesYourCreatures)
{
    startGame();
    Server_Card *mine = put(players[0], "Test Titan", ZoneNames::TABLE);
    Server_Card *theirs = put(players[1], "Test Titan", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Scorch", ZoneNames::STACK);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(mine->getDamage(), 0);
    EXPECT_EQ(theirs->getDamage(), 1);
}

TEST_F(CardEffectsTest, DamageAllRefusesAnUnknownPermanentAndChangesNothing)
{
    startGame();
    Server_Card *titan = put(players[1], "Test Titan", ZoneNames::TABLE);
    put(players[2], "Mystery Card", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Sweep", ZoneNames::STACK);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("Mystery Card")) << refusalOf(ges).toStdString();
    EXPECT_EQ(titan->getDamage(), 0);
    EXPECT_EQ(life(players[1]), 40);
}

TEST_F(CardEffectsTest, UntargetedDamageHitsTheDefinedPlayers)
{
    startGame();
    Server_Card *spell = put(players[0], "Test Pinch", ZoneNames::STACK);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(life(players[0]), 40);
    EXPECT_EQ(life(players[1]), 38);
    EXPECT_EQ(life(players[2]), 38);
}

TEST_F(CardEffectsTest, LifelinkAndDeathtouchSourcesRefuseDamage)
{
    startGame();
    Server_Card *titan = put(players[1], "Test Titan", ZoneNames::TABLE);
    for (const char *name : {"Test Leech", "Test Fang"}) {
        Server_Card *spell = put(players[0], name, ZoneNames::STACK);
        ASSERT_EQ(arrow(players[0], spell, titan), Response::RespOk);
        GameEventStorage ges;
        EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
        EXPECT_TRUE(refusalOf(ges).contains("resolve it by hand")) << refusalOf(ges).toStdString();
        ASSERT_TRUE(players[0]->deleteArrow(players[0]->getArrows().firstKey()));
    }
    EXPECT_EQ(titan->getDamage(), 0);
}

TEST_F(CardEffectsTest, DamageReplacementRefusesDamageToCreatures)
{
    startGame();
    put(players[2], "Test Mantle", ZoneNames::TABLE);
    Server_Card *titan = put(players[1], "Test Titan", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, titan), Response::RespOk);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("Test Mantle")) << refusalOf(ges).toStdString();
    EXPECT_EQ(titan->getDamage(), 0);
}

TEST_F(CardEffectsTest, UndoRemovesMarkedDamage)
{
    startGame();
    Server_Card *titan = put(players[1], "Test Titan", ZoneNames::TABLE);
    titan->setDamage(1);
    Server_Card *spell = put(players[0], "Test Zap", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, titan), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    ASSERT_EQ(titan->getDamage(), 2);
    GameEventStorage undoGes;
    ASSERT_EQ(undoResolve(players[0], undoGes), Response::RespOk);
    EXPECT_EQ(titan->getDamage(), 1);
}

TEST_F(CardEffectsTest, UndoBringsBackAKilledCreatureWithCountersAttachmentsAndEarlierDamage)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *sword = put(players[1], "Test Sword", ZoneNames::TABLE);
    ASSERT_TRUE(bear->setCounter(0, 3));
    bear->setDamage(1);
    ResponseContainer rc(0);
    GameEventStorage setup;
    Command_AttachCard attach;
    attach.set_start_zone(ZoneNames::TABLE);
    attach.set_card_id(sword->getId());
    attach.set_target_player_id(players[1]->getPlayerId());
    attach.set_target_zone(ZoneNames::TABLE);
    attach.set_target_card_id(bear->getId());
    ASSERT_EQ(players[1]->cmdAttachCard(attach, rc, setup), Response::RespOk);
    Server_Card *spell = put(players[0], "Test Zap", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    ASSERT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 0);

    GameEventStorage undoGes;
    ASSERT_EQ(undoResolve(players[0], undoGes), Response::RespOk);
    ASSERT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 1);
    Server_Card *back = nullptr;
    for (Server_Card *c : zone(players[1], ZoneNames::TABLE)->getCards()) {
        back = c->getName() == "Test Bear" ? c : back;
    }
    EXPECT_EQ(back->getCounter(0), 3);
    EXPECT_EQ(back->getDamage(), 1);
    EXPECT_EQ(back->getAttachedCards().size(), 1);
}

TEST_F(CardEffectsTest, UndoRestoresPlaneswalkerLoyaltyAndRecreatesAKilledToken)
{
    startGame();
    Server_Card *walker = put(players[1], "Test Walker", ZoneNames::TABLE);
    ASSERT_TRUE(walker->setCounter(5, 4));
    Server_Card *bolt = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], bolt, walker), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], bolt, ges), Response::RespOk) << refusalOf(ges).toStdString();
    ASSERT_EQ(walker->getCounter(5), 1);
    GameEventStorage undoGes;
    ASSERT_EQ(undoResolve(players[0], undoGes), Response::RespOk);
    EXPECT_EQ(walker->getCounter(5), 4);

    ResponseContainer rc(0);
    GameEventStorage setup;
    Command_CreateToken token;
    token.set_zone(ZoneNames::TABLE);
    token.set_card_name("Pebble");
    token.set_pt("1/1");
    token.set_destroy_on_zone_change(true);
    ASSERT_EQ(players[1]->cmdCreateToken(token, rc, setup), Response::RespOk);
    Server_Card *pebble = nullptr;
    for (Server_Card *c : zone(players[1], ZoneNames::TABLE)->getCards()) {
        pebble = c->getName() == "Pebble" ? c : pebble;
    }
    Server_Card *zap = put(players[0], "Test Zap", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], zap, pebble), Response::RespOk);
    GameEventStorage ges2;
    ASSERT_EQ(resolve(players[0], zap, ges2), Response::RespOk) << refusalOf(ges2).toStdString();
    ASSERT_EQ(count(players[1], ZoneNames::TABLE, "Pebble"), 0);
    GameEventStorage undoGes2;
    ASSERT_EQ(undoResolve(players[0], undoGes2), Response::RespOk);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Pebble"), 1);
}

TEST_F(CardEffectsTest, UndoAfterATurnChangeOrAManualMoveSucceedsWithoutTouchingTheCard)
{
    startGame();
    Server_Card *titan = put(players[1], "Test Titan", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, titan), Response::RespOk);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    ASSERT_EQ(titan->getDamage(), 3);
    game->setActivePlayer(1);
    ASSERT_EQ(titan->getDamage(), 0);
    GameEventStorage undoGes;
    ASSERT_EQ(undoResolve(players[0], undoGes), Response::RespOk);
    EXPECT_EQ(titan->getDamage(), 0);

    Server_Card *second = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], second, titan), Response::RespOk);
    GameEventStorage ges2;
    ASSERT_EQ(resolve(players[0], second, ges2), Response::RespOk) << refusalOf(ges2).toStdString();
    CardToMove move;
    move.set_card_id(titan->getId());
    GameEventStorage moveGes;
    ASSERT_EQ(players[1]->moveCard(moveGes, zone(players[1], ZoneNames::TABLE), {&move},
                                   zone(players[1], ZoneNames::HAND), 0, 0),
              Response::RespOk);
    GameEventStorage undoGes2;
    EXPECT_EQ(undoResolve(players[0], undoGes2), Response::RespOk);
    EXPECT_EQ(count(players[1], ZoneNames::HAND, "Test Titan"), 1);
}

TEST_F(CardEffectsTest, StateDumpCarriesMarkedDamage)
{
    startGame();
    Server_Card *titan = put(players[1], "Test Titan", ZoneNames::TABLE);
    titan->setDamage(2);
    ServerInfo_Player info;
    players[1]->getInfo(&info, players[0], true, false);
    int seen = -1;
    for (const auto &z : info.zone_list()) {
        for (const auto &c : z.card_list()) {
            seen = c.id() == titan->getId() && z.name() == ZoneNames::TABLE ? c.damage() : seen;
        }
    }
    EXPECT_EQ(seen, 2);
}

TEST_F(CardEffectsTest, ActivePlayerChangeClearsDamageOnlyWhenCardEffectsAreAutomated)
{
    startGame();
    Server_Card *titan = put(players[1], "Test Titan", ZoneNames::TABLE);
    titan->setDamage(2);
    game->setActivePlayer(2);
    EXPECT_EQ(titan->getDamage(), 0);
    delete game;
    game = nullptr;
    startGame(false);
    Server_Card *plain = put(players[1], "Test Titan", ZoneNames::TABLE);
    plain->setDamage(2);
    game->setActivePlayer(2);
    EXPECT_EQ(plain->getDamage(), 2);
}

TEST_F(CardEffectsTest, ManualDamageEditsClampAreOwnCardsOnlyAndClearOnZoneChange)
{
    startGame();
    Server_Card *titan = put(players[1], "Test Titan", ZoneNames::TABLE);
    GameEventStorage ges;
    players[1]->setCardAttrHelper(ges, 1, ZoneNames::TABLE, titan->getId(), AttrDamage, QStringLiteral("7"));
    EXPECT_EQ(titan->getDamage(), 7);
    players[1]->setCardAttrHelper(ges, 1, ZoneNames::TABLE, titan->getId(), AttrDamage, QStringLiteral("-4"));
    EXPECT_EQ(titan->getDamage(), 0);
    players[1]->setCardAttrHelper(ges, 1, ZoneNames::TABLE, titan->getId(), AttrDamage, QStringLiteral("junk"));
    EXPECT_EQ(titan->getDamage(), 0);

    Command_SetCardAttr cmd;
    cmd.set_zone(ZoneNames::TABLE);
    cmd.set_card_id(titan->getId());
    cmd.set_attribute(AttrDamage);
    cmd.set_attr_value("3");
    ResponseContainer rc(0);
    GameEventStorage other;
    players[0]->cmdSetCardAttr(cmd, rc, other); // player 0 has no such card on their own battlefield
    EXPECT_EQ(titan->getDamage(), 0);
    GameEventStorage own;
    EXPECT_EQ(players[1]->cmdSetCardAttr(cmd, rc, own), Response::RespOk);
    EXPECT_EQ(titan->getDamage(), 3);

    ServerInfo_Card info;
    titan->getInfo(&info);
    EXPECT_EQ(info.damage(), 3);

    CardToMove move;
    move.set_card_id(titan->getId());
    GameEventStorage moveGes;
    ASSERT_EQ(players[1]->moveCard(moveGes, zone(players[1], ZoneNames::TABLE), {&move},
                                   zone(players[1], ZoneNames::HAND), 0, 0),
              Response::RespOk);
    Server_Card *inHand = zone(players[1], ZoneNames::HAND)->getCards().last();
    EXPECT_EQ(inHand->getDamage(), 0);
}

TEST_F(CardEffectsTest, OpponentOnlyDamageRefusesYouAndHitsOneOpponent)
{
    startGame();
    Server_Card *spell = put(players[0], "Test Jab", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, players[0]), Response::RespOk);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("opponent")) << refusalOf(ges).toStdString();
    EXPECT_EQ(life(players[0]), 40);

    ASSERT_TRUE(players[0]->deleteArrow(players[0]->getArrows().firstKey())); // the refused arrow stays
    ASSERT_EQ(arrow(players[0], spell, players[2]), Response::RespOk);
    GameEventStorage ges2;
    ASSERT_EQ(resolve(players[0], spell, ges2), Response::RespOk) << refusalOf(ges2).toStdString();
    EXPECT_EQ(life(players[0]), 40);
    EXPECT_EQ(life(players[1]), 40);
    EXPECT_EQ(life(players[2]), 38);
}

TEST_F(CardEffectsTest, TargetOffTheBattlefieldIsRefused)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::GRAVE);
    Server_Card *spell = put(players[0], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("not on the battlefield")) << refusalOf(ges).toStdString();
}

TEST_F(CardEffectsTest, HexproofStopsOpponentsButNotItsController)
{
    startGame();
    Server_Card *theirs = put(players[1], "Test Ward Bear", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, theirs), Response::RespOk);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("Hexproof")) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Ward Bear"), 1);

    Server_Card *mine = put(players[2], "Test Ward Bear", ZoneNames::TABLE);
    Server_Card *own = put(players[2], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[2], own, mine), Response::RespOk);
    GameEventStorage ges2;
    ASSERT_EQ(resolve(players[2], own, ges2), Response::RespOk) << refusalOf(ges2).toStdString();
    EXPECT_EQ(count(players[2], ZoneNames::GRAVE, "Test Ward Bear"), 1);
}

TEST_F(CardEffectsTest, DamageReplacementOnTheBattlefieldRefusesDamage)
{
    startGame();
    put(players[2], "Test Mantle", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, players[1]), Response::RespOk);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("Test Mantle")) << refusalOf(ges).toStdString();
    EXPECT_EQ(life(players[1]), 40);
}

TEST_F(CardEffectsTest, OptionalTargetWithoutAnArrowIsRefused)
{
    startGame();
    Server_Card *spell = put(players[0], "Test Maybe", ZoneNames::STACK);
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("no target")) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Maybe"), 1);
}

TEST_F(CardEffectsTest, ArrowDeletedByAPhaseChangeIsNoTarget)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    game->setActivePhase(game->getActivePhase() + 1);
    ASSERT_TRUE(players[0]->getArrows().isEmpty());
    GameEventStorage ges;
    EXPECT_EQ(resolve(players[0], spell, ges), Response::RespContextError);
    EXPECT_TRUE(refusalOf(ges).contains("draw an arrow")) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 1);
}

TEST_F(CardEffectsTest, UntargetedSpellIgnoresStrayArrows)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *spell = put(players[0], "Test Insight", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    const int hand = count(players[0], ZoneNames::HAND);
    GameEventStorage ges;
    ASSERT_EQ(resolve(players[0], spell, ges), Response::RespOk) << refusalOf(ges).toStdString();
    EXPECT_EQ(count(players[0], ZoneNames::HAND), hand + 2);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 1);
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

TEST_F(CardEffectsTest, UndoDestroyedStolenTargetReturnsToControllersBattlefield)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    ASSERT_NE(bear, nullptr);
    steal(players[1], bear, players[0]);
    ASSERT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 1);

    Server_Card *spell = put(players[0], "Test Smite", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    GameEventStorage resolveGes;
    ASSERT_EQ(resolve(players[0], spell, resolveGes), Response::RespOk) << refusalOf(resolveGes).toStdString();
    ASSERT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 0);
    ASSERT_EQ(count(players[1], ZoneNames::GRAVE, "Test Bear"), 1);

    GameEventStorage undoGes;
    ASSERT_EQ(undoResolve(players[0], undoGes), Response::RespOk);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Smite"), 1);
    EXPECT_EQ(count(players[1], ZoneNames::GRAVE, "Test Bear"), 0);
    EXPECT_EQ(count(players[0], ZoneNames::TABLE, "Test Bear"), 1);
    Server_Card *restoredBear = zone(players[0], ZoneNames::TABLE)->getCards().first();
    EXPECT_TRUE(restoredBear->getAnnotation().startsWith("Owner: B")) << restoredBear->getAnnotation().toStdString();
}

TEST_F(CardEffectsTest, UndoChangeZoneExileHandAndLibraryRestoresPermanents)
{
    startGame();
    // 1. Exile -> undo
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *banish = put(players[0], "Test Banish", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], banish, bear), Response::RespOk);
    GameEventStorage ges1;
    ASSERT_EQ(resolve(players[0], banish, ges1), Response::RespOk);
    ASSERT_EQ(count(players[1], ZoneNames::EXILE, "Test Bear"), 1);
    GameEventStorage undo1;
    ASSERT_EQ(undoResolve(players[0], undo1), Response::RespOk);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 1);
    EXPECT_EQ(count(players[1], ZoneNames::EXILE, "Test Bear"), 0);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Banish"), 1);

    // 2. Bottom of library -> undo
    Server_Card *restoredBear = zone(players[1], ZoneNames::TABLE)->getCards().first();
    Server_Card *bury = put(players[0], "Test Bury", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], bury, restoredBear), Response::RespOk);
    GameEventStorage ges2;
    ASSERT_EQ(resolve(players[0], bury, ges2), Response::RespOk);
    ASSERT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 0);
    ASSERT_EQ(zone(players[1], ZoneNames::DECK)->getCards().last()->getName(), "Test Bear");
    GameEventStorage undo2;
    ASSERT_EQ(undoResolve(players[0], undo2), Response::RespOk);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 1);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Bury"), 1);

    // 3. Top of library -> undo
    Server_Card *restoredBear2 = zone(players[1], ZoneNames::TABLE)->getCards().first();
    Server_Card *tuck = put(players[0], "Test Tuck", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], tuck, restoredBear2), Response::RespOk);
    GameEventStorage ges3;
    ASSERT_EQ(resolve(players[0], tuck, ges3), Response::RespOk);
    ASSERT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 0);
    ASSERT_EQ(zone(players[1], ZoneNames::DECK)->getCards().first()->getName(), "Test Bear");
    GameEventStorage undo3;
    ASSERT_EQ(undoResolve(players[0], undo3), Response::RespOk);
    EXPECT_EQ(count(players[1], ZoneNames::TABLE, "Test Bear"), 1);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Tuck"), 1);
}

TEST_F(CardEffectsTest, UndoTargetedDamageRestoresLife)
{
    startGame();
    Server_Card *bolt = put(players[0], "Test Bolt", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], bolt, players[1]), Response::RespOk);
    GameEventStorage resolveGes;
    ASSERT_EQ(resolve(players[0], bolt, resolveGes), Response::RespOk);
    ASSERT_EQ(life(players[1]), 37);

    GameEventStorage undoGes;
    ASSERT_EQ(undoResolve(players[0], undoGes), Response::RespOk);
    EXPECT_EQ(life(players[1]), 40);
    EXPECT_EQ(count(players[0], ZoneNames::STACK, "Test Bolt"), 1);
}

} // namespace
