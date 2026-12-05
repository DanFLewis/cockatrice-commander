/** @file zone_effect_test.cpp
 *  @brief Tests for ChangeZone out of a graveyard (ZONE-S2) and the battlefield-origin moves that share the family.
 *  @ingroup Tests
 */

#include "game/effect_handler.h"
#include "game/server_arrow.h"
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
#include <libcockatrice/protocol/pb/command_create_arrow.pb.h>
#include <libcockatrice/protocol/pb/command_deck_select.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_resolve_card.pb.h>
#include <libcockatrice/protocol/pb/command_query_valid_targets.pb.h>
#include <libcockatrice/protocol/pb/response_valid_targets.pb.h>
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

const char *kRaise = "Name:Test Raise\nManaCost:1 B\nTypes:Sorcery\n"
                     "A:SP$ ChangeZone | Origin$ Graveyard | Destination$ Hand | ValidTgts$ Creature | TgtPrompt$ x\n";
const char *kRaiseTwo = "Name:Test Raise Two\nManaCost:2 B\nTypes:Sorcery\n"
                        "A:SP$ ChangeZone | Origin$ Graveyard | Destination$ Hand | ValidTgts$ Creature | TargetMin$ 2 | TargetMax$ 2\n";
const char *kReanimate = "Name:Test Reanimate\nManaCost:1 B\nTypes:Sorcery\n"
                         "A:SP$ ChangeZone | Origin$ Graveyard | Destination$ Battlefield | ValidTgts$ Creature\n";
const char *kHate = "Name:Test Hate\nManaCost:B\nTypes:Instant\n"
                    "A:SP$ ChangeZone | Origin$ Graveyard | Destination$ Exile | ValidTgts$ Card\n";
const char *kBounce = "Name:Test Bounce\nManaCost:U\nTypes:Instant\n"
                      "A:SP$ ChangeZone | Origin$ Battlefield | Destination$ Hand | ValidTgts$ Creature\n";
const char *kBear = "Name:Test Bear\nManaCost:1 G\nTypes:Creature Bear\nPT:2/2\n";
const char *kSlow = "Name:Test Slow\nManaCost:1 G\nTypes:Creature Slug\nPT:1/1\n"
                    "R:Event$ Moved | ValidCard$ Card.Self | Destination$ Battlefield | ReplaceWith$ ETBTapped | "
                    "ReplacementResult$ Updated | Description$ CARDNAME enters tapped.\n"
                    "SVar:ETBTapped:DB$ Tap | Defined$ Self | ETB$ True\n";
const char *kAuraCard = "Name:Test Aura\nManaCost:1 W\nTypes:Enchantment Aura\nK:Enchant:Creature\n"
                        "A:SP$ Attach | Cost$ 1 W | ValidTgts$ Creature\n";

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Raise", "Test Raise Two", "Test Reanimate", "Test Hate", "Test Bounce", "Test Aura", "Test Slow", "Test Bear", "Test Bear"}) {
        deck.addCard(name, "main");
    }
    for (int i = 0; i < 10; ++i) {
        deck.addCard("Forest", "main");
    }
    return deck.writeToString_Native().toStdString();
}

class ZoneEffectTest : public ::testing::Test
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
        server.library.addScript("raise", kRaise);
        server.library.addScript("raisetwo", kRaiseTwo);
        server.library.addScript("reanimate", kReanimate);
        server.library.addScript("hate", kHate);
        server.library.addScript("bounce", kBounce);
        server.library.addScript("bear", kBear);
        server.library.addScript("slow", kSlow);
        server.library.addScript("aura", kAuraCard);
        server.library.addScript("forest", "Name:Forest\nTypes:Basic Land Forest\n");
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

    /// Moves the first card called @p name from the library to @p to and returns it.
    static Server_Card *put(Server_Player *player, const QString &name, const char *to)
    {
        Server_CardZone *deck = player->getZones().value(ZoneNames::DECK);
        Server_CardZone *dest = player->getZones().value(to);
        const QList<Server_Card *> cards = deck->getCards();
        for (int i = 0; i < cards.size(); ++i) {
            if (cards[i]->getName() == name) {
                const QList<Server_Card *> before = dest->getCards();
                CardToMove move;
                move.set_card_id(i); // the library addresses cards by position
                GameEventStorage ges;
                EXPECT_EQ(player->moveCard(ges, deck, {&move}, dest, 0, 0), Response::RespOk);
                for (Server_Card *moved : dest->getCards()) {
                    if (!before.contains(moved)) {
                        return moved;
                    }
                }
            }
        }
        ADD_FAILURE() << "no " << name.toStdString();
        return nullptr;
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

    static Server_CardZone *zone(Server_Player *p, const char *name)
    {
        return p->getZones().value(name);
    }

    const rules::CardFace &face(const QString &name) const
    {
        const auto lookup = server.library.find(name);
        EXPECT_TRUE(lookup);
        return lookup.script->faces[lookup.face];
    }
};


static Response::ResponseCode queryTargets(Server_Player *player, const Server_Card *spell, Response_ValidTargets &out)
{
    Command_QueryValidTargets cmd;
    cmd.set_card_id(spell->getId());
    ResponseContainer rc(0);
    GameEventStorage ges;
    const auto code = player->cmdQueryValidTargets(cmd, rc, ges);
    if (code == Response::RespOk) {
        if (const auto *re = dynamic_cast<const Response_ValidTargets *>(rc.getResponseExtension())) {
            out = *re;
        }
    }
    return code;
}

} // namespace

TEST_F(ZoneEffectTest, SupportCheck)
{
    using rules::checkAbilityLink;
    using rules::ScriptAbility;
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("SP$ ChangeZone | Origin$ Graveyard | Destination$ Battlefield | ValidTgts$ Creature")),
              QStringList{});
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("SP$ ChangeZone | Origin$ Hand | Destination$ Battlefield | ValidTgts$ Creature")),
              (QStringList{"zone:ChangeZone.Origin.Hand", "zone:ChangeZone.Destination.Battlefield"}));
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("SP$ ChangeZone | Origin$ Graveyard | Destination$ Hand | ChangeNum$ 2 | ValidTgts$ Creature")).isEmpty());
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("SP$ ChangeZone | Origin$ Graveyard | Destination$ Graveyard | ValidTgts$ Creature")).isEmpty());
}

TEST_F(ZoneEffectTest, RegrowthReturnsAGraveyardCardToHandAndUndoes)
{
    startGame();
    Server_Card *bear = put(players[1], "Test Bear", ZoneNames::GRAVE);
    Server_Card *spell = put(players[0], "Test Raise", ZoneNames::STACK);
    ASSERT_NE(bear, nullptr);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    ASSERT_EQ(resolve(players[0], spell), Response::RespOk);
    EXPECT_EQ(zone(players[1], ZoneNames::GRAVE)->getCards().size(), 0);
    EXPECT_EQ(zone(players[1], ZoneNames::HAND)->getCards().last()->getName(), QStringLiteral("Test Bear"));
    ASSERT_EQ(undoResolve(players[0]), Response::RespOk);
    EXPECT_EQ(zone(players[1], ZoneNames::GRAVE)->getCards().size(), 1);
}

TEST_F(ZoneEffectTest, RegrowthOfTwoGraveyardCardsIsOneUndoUnit)
{
    startGame();
    Server_Card *a = put(players[1], "Test Bear", ZoneNames::GRAVE);
    Server_Card *b = put(players[1], "Test Bear", ZoneNames::GRAVE);
    Server_Card *spell = put(players[0], "Test Raise Two", ZoneNames::STACK);
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);
    ASSERT_EQ(arrow(players[0], spell, a), Response::RespOk);
    ASSERT_EQ(arrow(players[0], spell, b), Response::RespOk);
    ASSERT_EQ(resolve(players[0], spell), Response::RespOk);
    EXPECT_EQ(zone(players[1], ZoneNames::GRAVE)->getCards().size(), 0);
    ASSERT_EQ(undoResolve(players[0]), Response::RespOk);
    EXPECT_EQ(zone(players[1], ZoneNames::GRAVE)->getCards().size(), 2);
}

TEST_F(ZoneEffectTest, UndoIsRefusedOnceTheCardHasMoved)
{
    startGame();
    Server_Card *bear = put(players[0], "Test Bear", ZoneNames::GRAVE);
    Server_Card *spell = put(players[0], "Test Reanimate", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    ASSERT_EQ(resolve(players[0], spell), Response::RespOk);
    Server_CardZone *table = zone(players[0], ZoneNames::TABLE);
    ASSERT_EQ(table->getCards().size(), 1);
    Server_Card *onTable = table->getCards().first();
    // it left the destination: undo refuses
    CardToMove m;
    m.set_card_id(onTable->getId());
    GameEventStorage ges;
    ASSERT_EQ(players[0]->moveCard(ges, table, {&m}, zone(players[0], ZoneNames::EXILE), 0, 0), Response::RespOk);
    EXPECT_EQ(undoResolve(players[0]), Response::RespContextError);
}

TEST_F(ZoneEffectTest, ReanimateEntersTappedWhenTheScriptSaysSo)
{
    startGame();
    Server_Card *slow = put(players[0], "Test Slow", ZoneNames::GRAVE);
    Server_Card *spell = put(players[0], "Test Reanimate", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, slow), Response::RespOk);
    ASSERT_EQ(resolve(players[0], spell), Response::RespOk);
    ASSERT_EQ(zone(players[0], ZoneNames::TABLE)->getCards().size(), 1);
    EXPECT_TRUE(zone(players[0], ZoneNames::TABLE)->getCards().first()->getTapped());
}

TEST_F(ZoneEffectTest, GraveyardHateExilesAnOpponentsCard)
{
    startGame();
    Server_Card *bear = put(players[2], "Test Bear", ZoneNames::GRAVE);
    Server_Card *spell = put(players[0], "Test Hate", ZoneNames::STACK);
    ASSERT_EQ(arrow(players[0], spell, bear), Response::RespOk);
    ASSERT_EQ(resolve(players[0], spell), Response::RespOk);
    EXPECT_EQ(zone(players[2], ZoneNames::EXILE)->getCards().size(), 1);
    EXPECT_EQ(zone(players[2], ZoneNames::GRAVE)->getCards().size(), 0);
}

TEST_F(ZoneEffectTest, BattlefieldOriginStillBouncesAndGraveyardIsNotListedForIt)
{
    startGame();
    Server_Card *onTable = put(players[1], "Test Bear", ZoneNames::TABLE);
    Server_Card *inGrave = put(players[1], "Test Bear", ZoneNames::GRAVE);
    Server_Card *bounce = put(players[0], "Test Bounce", ZoneNames::STACK);
    Response_ValidTargets out;
    ASSERT_EQ(queryTargets(players[0], bounce, out), Response::RespOk);
    ASSERT_EQ(out.legal_cards_size(), 1);
    EXPECT_EQ(out.legal_cards(0).card_id(), onTable->getId());
    Server_Card *raise = put(players[0], "Test Raise", ZoneNames::STACK);
    Response_ValidTargets out2;
    ASSERT_EQ(queryTargets(players[0], raise, out2), Response::RespOk);
    ASSERT_EQ(out2.legal_cards_size(), 1);
    EXPECT_EQ(out2.legal_cards(0).card_id(), inGrave->getId());
    ASSERT_EQ(arrow(players[0], bounce, onTable), Response::RespOk);
    ASSERT_EQ(resolve(players[0], bounce), Response::RespOk);
    EXPECT_EQ(zone(players[1], ZoneNames::HAND)->getCards().size(), 1);
}
