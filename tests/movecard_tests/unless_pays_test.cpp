/** @file unless_pays_test.cpp
 *  @brief UnlessCost$ prompts to the paying player (PROMPT-S6).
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
#include <libcockatrice/protocol/pb/command_prompt_response.pb.h>
#include <libcockatrice/protocol/pb/event_prompt_request.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_prompt.pb.h>
#include <libcockatrice/rules/unless_spec.h>
#include "game/server_mana.h"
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
    {"tithe", "Name:Test Tithe\nManaCost:3 W\nTypes:Enchantment\n"
              "T:Mode$ Drawn | ValidCard$ Card.OppOwn | TriggerZones$ Battlefield | Execute$ TrigLife\n"
              "SVar:TrigLife:DB$ GainLife | LifeAmount$ 3 | UnlessCost$ 2 | UnlessPayer$ TriggeredCardController\n"},
    {"toll", "Name:Test Toll\nManaCost:3 W\nTypes:Enchantment\n"
             "T:Mode$ Drawn | ValidCard$ Card.OppOwn | TriggerZones$ Battlefield | Execute$ TrigLife\n"
             "SVar:TrigLife:DB$ GainLife | LifeAmount$ 3 | UnlessCost$ 2 | UnlessPayer$ TriggeredCardController | "
             "UnlessSwitched$ True\n"},
    {"tax", "Name:Test Tax\nManaCost:1\nTypes:Sorcery\n"
            "A:SP$ GainLife | LifeAmount$ 2 | UnlessCost$ 1 W | UnlessPayer$ You\n"},
    {"hard", "Name:Test Hard\nManaCost:1\nTypes:Sorcery\n"
             "A:SP$ GainLife | LifeAmount$ 2 | UnlessCost$ PayLife<2> | UnlessPayer$ You\n"},
    {"leak", "Name:Test Leak\nManaCost:1 U\nTypes:Instant\n"
             "A:SP$ Counter | TargetType$ Spell | ValidTgts$ Card | UnlessCost$ 3\n"},
    {"sink", "Name:Test Sink\nManaCost:X U\nTypes:Instant\n"
             "A:SP$ Counter | TargetType$ Spell | ValidTgts$ Card | UnlessCost$ X\nSVar:X:Count$xPaid\n"},
    {"tariff", "Name:Test Tariff\nManaCost:X\nTypes:Sorcery\n"
               "A:SP$ GainLife | LifeAmount$ 2 | UnlessCost$ X | UnlessPayer$ You\nSVar:X:Count$xPaid\n"},
    {"pick", "Name:Test Pick\nManaCost:1\nTypes:Sorcery\n"
             "A:SP$ GainLife | LifeAmount$ 2 | UnlessCost$ Y | UnlessPayer$ You\nSVar:Y:Count$ChosenNumber\n"},
    {"insight", "Name:Test Insight\nManaCost:2 U\nTypes:Sorcery\nA:SP$ Draw | NumCards$ 1\n"},
    {"forest", "Name:Forest\nTypes:Basic Land Forest\n"},
};

std::string makeDeck()
{
    DeckList deck;
    for (const char *name : {"Test Tithe", "Test Toll", "Test Tax", "Test Hard", "Test Leak", "Test Sink", "Test Tariff", "Test Pick", "Test Insight"}) {
        deck.addCard(name, "main");
    }
    for (int i = 0; i < 20; ++i) {
        deck.addCard("Forest", "main");
    }
    return deck.writeToString_Native().toStdString();
}

class UnlessPaysTest : public ::testing::Test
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
                if (cards[index]->getName() != name || qstrcmp(from, to) == 0) {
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

    Response::ResponseCode stackArrowCmd(Server_Player *from, Server_Card *source, Server_Player *to, Server_Card *target)
    {
        GameCommand command;
        auto *cmd = command.MutableExtension(Command_CreateArrow::ext);
        cmd->set_start_player_id(from->getPlayerId());
        cmd->set_start_zone(ZoneNames::STACK);
        cmd->set_start_card_id(source->getId());
        cmd->set_target_player_id(to->getPlayerId());
        cmd->set_target_zone(ZoneNames::STACK);
        cmd->set_target_card_id(target->getId());
        return send(from, command);
    }

    static int countIn(Server_Player *player, const char *zoneName, const QString &name)
    {
        int n = 0;
        for (const Server_Card *card : zone(player, zoneName)->getCards()) {
            n += card->getName() == name ? 1 : 0;
        }
        return n;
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

int lifeOf(Server_Player *player)
{
    return player->getCounters().value(0)->getCount();
}

TEST(UnlessSpecTest, ParsesWhatTheServerCanAsk)
{
    using rules::UnlessSpec;
    const auto parse = [](const char *text) { return UnlessSpec::parse(rules::ScriptAbility::parse(text)); };
    UnlessSpec spec = parse("DB$ Token | UnlessCost$ 2 | UnlessPayer$ TriggeredCardController");
    EXPECT_TRUE(spec.isSupported());
    EXPECT_EQ(spec.payer, UnlessSpec::Payer::Triggering);
    EXPECT_FALSE(spec.switched);
    spec = parse("DB$ GainLife | UnlessCost$ 1 W | UnlessSwitched$ True");
    EXPECT_TRUE(spec.isSupported());
    EXPECT_EQ(spec.payer, UnlessSpec::Payer::You);
    EXPECT_TRUE(spec.switched);
    EXPECT_FALSE(parse("DB$ GainLife").present);
    spec = parse("DB$ Counter | UnlessCost$ 2");
    EXPECT_TRUE(spec.isSupported());
    EXPECT_EQ(spec.payer, UnlessSpec::Payer::Targeted) << "a counterspell's payer is the countered spell's controller";
    EXPECT_EQ(parse("DB$ Counter | UnlessCost$ 2 | UnlessPayer$ You").payer, UnlessSpec::Payer::You);
    EXPECT_EQ(parse("DB$ Tap | UnlessCost$ 1 | UnlessPayer$ TargetedController").payer, UnlessSpec::Payer::Targeted);
    EXPECT_EQ(parse("DB$ GainLife | UnlessCost$ PayLife<2>").unsupported, QStringList{QStringLiteral("unless:cost:PayLife<2>")});
    EXPECT_EQ(parse("DB$ GainLife | UnlessCost$ X").unsupported, QStringList{QStringLiteral("unless:cost:X")});
    // UNLESS-VARIABLE-MANA: with the face's SVars an X the evaluator reads is a variable amount.
    const QMap<QString, QString> svars{{"X", "Count$xPaid"}, {"Y", "Count$ChosenNumber"}};
    const auto withSvars = [&svars](const char *text) {
        return UnlessSpec::parse(rules::ScriptAbility::parse(text), &svars);
    };
    spec = withSvars("DB$ Counter | UnlessCost$ X");
    EXPECT_TRUE(spec.isSupported());
    EXPECT_TRUE(spec.variable);
    EXPECT_EQ(spec.amountText, QStringLiteral("X"));
    EXPECT_FALSE(withSvars("DB$ GainLife | UnlessCost$ 2").variable);
    spec = withSvars("DB$ GainLife | UnlessCost$ Y");
    EXPECT_FALSE(spec.isSupported());
    ASSERT_EQ(spec.unsupported.size(), 1);
    EXPECT_TRUE(spec.unsupported.first().startsWith(QStringLiteral("unless:cost:Y:"))) << spec.unsupported.first().toStdString();
    EXPECT_EQ(withSvars("DB$ GainLife | UnlessCost$ Z").unsupported, QStringList{QStringLiteral("unless:cost:Z")});
    EXPECT_EQ(parse("DB$ GainLife | UnlessCost$ 2 | UnlessPayer$ Targeted").unsupported,
              QStringList{QStringLiteral("unless:payer:Targeted")});
    const rules::ScriptAbility stripped = UnlessSpec::stripped(
        rules::ScriptAbility::parse("DB$ GainLife | LifeAmount$ 2 | UnlessCost$ 2 | UnlessPayer$ You | SubAbility$ X"));
    EXPECT_FALSE(stripped.has(QStringLiteral("UnlessCost")));
    EXPECT_FALSE(stripped.has(QStringLiteral("UnlessPayer")));
    EXPECT_EQ(stripped.param(QStringLiteral("LifeAmount")), QStringLiteral("2"));
    EXPECT_EQ(stripped.param(QStringLiteral("SubAbility")), QStringLiteral("X"));
}

TEST(UnlessSpecTest, SupportCheckJudgesTheEffectWithoutIt)
{
    using rules::checkAbilityLink;
    using rules::ScriptAbility;
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ GainLife | LifeAmount$ 3 | UnlessCost$ 2 | UnlessPayer$ You")),
              QStringList{});
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ GainLife | LifeAmount$ 3 | UnlessCost$ Discard<1/Card>")),
              QStringList{QStringLiteral("unless:cost:Discard<1/Card>")});
    EXPECT_TRUE(checkAbilityLink(ScriptAbility::parse("DB$ GainLife | LifeAmount$ X | UnlessCost$ 2"))
                    .contains(QStringLiteral("expr:GainLife.LifeAmount")));
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ Counter | UnlessCost$ 2 | TargetType$ Spell | ValidTgts$ Card")),
              QStringList{});
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ Counter | UnlessCost$ 2 | Defined$ TriggeredSourceSA")),
              QStringList{QStringLiteral("unless:payer:TargetedController")})
        << "the payer is read from the link's own target only";
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ Counter | UnlessCost$ X | TargetType$ Spell | ValidTgts$ Card")),
              QStringList{QStringLiteral("unless:cost:X")});
}

TEST(UnlessSpecTest, SupportCheckReadsVariableAmountsFromTheFacesSvars)
{
    using rules::checkAbilityLink;
    using rules::ScriptAbility;
    const QMap<QString, QString> svars{{"X", "Count$xPaid"}, {"Y", "Count$ChosenNumber"}};
    const rules::TriggerScope scope;
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ Counter | UnlessCost$ X | TargetType$ Spell | ValidTgts$ Card"),
                               false, &svars, scope, true),
              QStringList{});
    const QStringList vetoed = checkAbilityLink(
        ScriptAbility::parse("DB$ Counter | UnlessCost$ Y | TargetType$ Spell | ValidTgts$ Card"), false, &svars, scope, true);
    ASSERT_EQ(vetoed.size(), 1);
    EXPECT_TRUE(vetoed.first().startsWith(QStringLiteral("unless:cost:Y:")));
}

TEST_F(UnlessPaysTest, VariableCounterUnlessDeclineCountersTheSpell)
{
    startGame();
    Server_Card *victim = place(players[1], "Test Insight", ZoneNames::STACK);
    Server_Card *sink = place(players[0], "Test Sink", ZoneNames::STACK);
    ASSERT_EQ(stackArrowCmd(players[0], sink, players[1], victim), Response::RespOk);
    sink->setXPaid(3);
    ASSERT_EQ(resolveCmd(players[0], sink), Response::RespOk);
    const PendingResolve *pending = game->getPendingResolve();
    ASSERT_NE(pending, nullptr);
    EXPECT_EQ(pending->spec.kind, PromptSpec::UnlessPay);
    EXPECT_EQ(pending->responderId, players[1]->getPlayerId());
    EXPECT_TRUE(pending->spec.text.contains(QStringLiteral("{3}"))) << pending->spec.text.toStdString();
    Command_PromptResponse decline;
    decline.set_prompt_id(pending->promptId);
    decline.add_option(1);
    GameEventStorage ges;
    ResponseContainer rc2(0);
    ASSERT_EQ(players[1]->cmdPromptResponse(decline, rc2, ges), Response::RespOk);
    EXPECT_EQ(countIn(players[1], ZoneNames::GRAVE, "Test Insight"), 1) << "declined: countered";
}

TEST_F(UnlessPaysTest, VariableCounterUnlessPayingSpendsXAndUndoReturnsIt)
{
    startGame();
    Server_Card *victim = place(players[1], "Test Insight", ZoneNames::STACK);
    Server_Card *sink = place(players[0], "Test Sink", ZoneNames::STACK);
    ASSERT_EQ(stackArrowCmd(players[0], sink, players[1], victim), Response::RespOk);
    sink->setXPaid(3);
    const int green = ManaTapper::counterIdFor(players[1], QLatin1Char('G'));
    ASSERT_GE(green, 0);
    EXPECT_TRUE(players[1]->getCounters().value(green)->setCount(5));
    ASSERT_EQ(resolveCmd(players[0], sink), Response::RespOk);
    ASSERT_NE(game->getPendingResolve(), nullptr);
    Command_PromptResponse pay;
    pay.set_prompt_id(game->getPendingResolve()->promptId);
    pay.add_option(0);
    GameEventStorage ges;
    ResponseContainer rc2(0);
    ASSERT_EQ(players[1]->cmdPromptResponse(pay, rc2, ges), Response::RespOk);
    EXPECT_EQ(countIn(players[1], ZoneNames::STACK, "Test Insight"), 1) << "paid: not countered";
    EXPECT_EQ(players[1]->getCounters().value(green)->getCount(), 2) << "X = 3 mana taken";

    Command_UndoResolve undo;
    GameEventStorage undoGes;
    EXPECT_EQ(players[0]->cmdUndoResolve(undo, rc2, undoGes), Response::RespOk);
    EXPECT_EQ(players[1]->getCounters().value(green)->getCount(), 5);
}

TEST_F(UnlessPaysTest, VariableCounterUnlessWithAShortPoolDeductsNothing)
{
    startGame();
    Server_Card *victim = place(players[1], "Test Insight", ZoneNames::STACK);
    Server_Card *sink = place(players[0], "Test Sink", ZoneNames::STACK);
    ASSERT_EQ(stackArrowCmd(players[0], sink, players[1], victim), Response::RespOk);
    sink->setXPaid(3);
    const int green = ManaTapper::counterIdFor(players[1], QLatin1Char('G'));
    EXPECT_TRUE(players[1]->getCounters().value(green)->setCount(1));
    ASSERT_EQ(resolveCmd(players[0], sink), Response::RespOk);
    ASSERT_NE(game->getPendingResolve(), nullptr);
    Command_PromptResponse pay;
    pay.set_prompt_id(game->getPendingResolve()->promptId);
    pay.add_option(0);
    GameEventStorage ges;
    ResponseContainer rc2(0);
    ASSERT_EQ(players[1]->cmdPromptResponse(pay, rc2, ges), Response::RespOk);
    EXPECT_EQ(players[1]->getCounters().value(green)->getCount(), 1) << "the pool can't cover X: paid by hand";
    EXPECT_EQ(countIn(players[1], ZoneNames::STACK, "Test Insight"), 1);
}

TEST_F(UnlessPaysTest, VariableUnlessOfZeroAsksNothingAndCountsAsPaid)
{
    startGame();
    Server_Card *victim = place(players[1], "Test Insight", ZoneNames::STACK);
    Server_Card *sink = place(players[0], "Test Sink", ZoneNames::STACK);
    ASSERT_EQ(stackArrowCmd(players[0], sink, players[1], victim), Response::RespOk);
    sink->setXPaid(0);
    ASSERT_EQ(resolveCmd(players[0], sink), Response::RespOk);
    EXPECT_EQ(game->getPendingResolve(), nullptr);
    EXPECT_EQ(countIn(players[1], ZoneNames::STACK, "Test Insight"), 1) << "nothing owed: the spell is not countered";
}

TEST_F(UnlessPaysTest, VariableUnlessWithNoRecordedXStaysManual)
{
    startGame();
    Server_Card *victim = place(players[1], "Test Insight", ZoneNames::STACK);
    Server_Card *sink = place(players[0], "Test Sink", ZoneNames::STACK);
    ASSERT_EQ(stackArrowCmd(players[0], sink, players[1], victim), Response::RespOk);
    ASSERT_NE(resolveCmd(players[0], sink), Response::RespOk) << "a manual cast charged no X";
    EXPECT_EQ(game->getPendingResolve(), nullptr);
    EXPECT_EQ(countIn(players[1], ZoneNames::STACK, "Test Insight"), 1);
}

TEST_F(UnlessPaysTest, VariableUnlessForTheCasterAsksTheCasterForX)
{
    startGame();
    Server_Card *spell = place(players[0], "Test Tariff", ZoneNames::STACK);
    ASSERT_NE(spell, nullptr);
    spell->setXPaid(2);
    const int life = lifeOf(players[0]);
    ASSERT_EQ(resolveCmd(players[0], spell), Response::RespOk);
    const PendingResolve *pending = game->getPendingResolve();
    ASSERT_NE(pending, nullptr);
    EXPECT_EQ(pending->responderId, players[0]->getPlayerId());
    EXPECT_TRUE(pending->spec.text.contains(QStringLiteral("{2}")));
    Command_PromptResponse decline;
    decline.set_prompt_id(pending->promptId);
    decline.add_option(1);
    GameEventStorage ges;
    ResponseContainer rc2(0);
    ASSERT_EQ(players[0]->cmdPromptResponse(decline, rc2, ges), Response::RespOk);
    EXPECT_EQ(lifeOf(players[0]), life + 2);
}

TEST_F(UnlessPaysTest, UnreadableVariableAmountStaysManual)
{
    startGame();
    Server_Card *spell = place(players[0], "Test Pick", ZoneNames::STACK);
    ASSERT_NE(spell, nullptr);
    const int life = lifeOf(players[0]);
    ASSERT_NE(resolveCmd(players[0], spell), Response::RespOk);
    EXPECT_EQ(game->getPendingResolve(), nullptr);
    EXPECT_EQ(lifeOf(players[0]), life);
}

TEST_F(UnlessPaysTest, VariableCounterUnlessWithoutAutomationAsksNothing)
{
    startGame(false);
    Server_Card *victim = place(players[1], "Test Insight", ZoneNames::STACK);
    Server_Card *sink = place(players[0], "Test Sink", ZoneNames::STACK);
    ASSERT_EQ(stackArrowCmd(players[0], sink, players[1], victim), Response::RespOk);
    sink->setXPaid(3);
    resolveCmd(players[0], sink);
    EXPECT_EQ(game->getPendingResolve(), nullptr);
    EXPECT_EQ(countIn(players[1], ZoneNames::STACK, "Test Insight"), 1);
}

TEST_F(UnlessPaysTest, OpponentDeclinesAndTheEffectHappens)
{
    startGame();
    place(players[0], "Test Tithe", ZoneNames::TABLE);
    ASSERT_EQ(drawCmd(players[1], 1), Response::RespOk);
    ASSERT_EQ(offers(players[0]).size(), 1);
    Server_Card *offer = offers(players[0])[0];
    const int life = lifeOf(players[0]);

    ASSERT_EQ(resolveCmd(players[0], offer), Response::RespOk);
    const PendingResolve *pending = game->getPendingResolve();
    ASSERT_NE(pending, nullptr);
    EXPECT_EQ(pending->spec.kind, PromptSpec::UnlessPay);
    EXPECT_EQ(pending->responderId, players[1]->getPlayerId()) << "the drawing opponent answers, not the watcher";
    EXPECT_EQ(int(ServerInfo_Prompt::UNLESS_PAY), 7);
    EXPECT_EQ(lifeOf(players[0]), life) << "nothing happens before the answer";

    Command_PromptResponse wrong;
    wrong.set_prompt_id(pending->promptId);
    wrong.add_option(1);
    GameEventStorage ges;
    ResponseContainer rc2(0);
    EXPECT_EQ(players[0]->cmdPromptResponse(wrong, rc2, ges), Response::RespFunctionNotAllowed)
        << "the caster can't answer for the payer";
    ASSERT_NE(game->getPendingResolve(), nullptr);

    Command_PromptResponse decline;
    decline.set_prompt_id(game->getPendingResolve()->promptId);
    decline.add_option(1);
    ASSERT_EQ(players[1]->cmdPromptResponse(decline, rc2, ges), Response::RespOk);
    EXPECT_EQ(game->getPendingResolve(), nullptr);
    EXPECT_EQ(lifeOf(players[0]), life + 3);
}

TEST_F(UnlessPaysTest, PayingSpendsTheMana)
{
    startGame();
    place(players[0], "Test Tithe", ZoneNames::TABLE);
    ASSERT_EQ(drawCmd(players[1], 1), Response::RespOk);
    Server_Card *offer = offers(players[0])[0];
    const int life = lifeOf(players[0]);
    const int green = ManaTapper::counterIdFor(players[1], QLatin1Char('G'));
    const int colorless = ManaTapper::counterIdFor(players[1], QLatin1Char('C'));
    ASSERT_GE(green, 0);
    ASSERT_GE(colorless, 0);
    EXPECT_TRUE(players[1]->getCounters().value(green)->setCount(2));
    EXPECT_TRUE(players[1]->getCounters().value(colorless)->setCount(1));

    ASSERT_EQ(resolveCmd(players[0], offer), Response::RespOk);
    Command_PromptResponse pay;
    pay.set_prompt_id(game->getPendingResolve()->promptId);
    pay.add_option(0);
    GameEventStorage ges;
    ResponseContainer rc2(0);
    ASSERT_EQ(players[1]->cmdPromptResponse(pay, rc2, ges), Response::RespOk);
    EXPECT_EQ(lifeOf(players[0]), life) << "paid: the effect does not happen";
    EXPECT_EQ(players[1]->getCounters().value(colorless)->getCount(), 0) << "colourless goes first";
    EXPECT_EQ(players[1]->getCounters().value(green)->getCount(), 1);

    // One undo unit: the mana comes back.
    Command_UndoResolve undo;
    GameEventStorage undoGes;
    EXPECT_EQ(players[0]->cmdUndoResolve(undo, rc2, undoGes), Response::RespOk);
    EXPECT_EQ(players[1]->getCounters().value(colorless)->getCount(), 1);
    EXPECT_EQ(players[1]->getCounters().value(green)->getCount(), 2);
}

TEST_F(UnlessPaysTest, PayingWithAnEmptyPoolIsLeftToThePlayers)
{
    startGame();
    place(players[0], "Test Tithe", ZoneNames::TABLE);
    ASSERT_EQ(drawCmd(players[1], 1), Response::RespOk);
    Server_Card *offer = offers(players[0])[0];
    const int life = lifeOf(players[0]);
    ASSERT_EQ(resolveCmd(players[0], offer), Response::RespOk);
    Command_PromptResponse pay;
    pay.set_prompt_id(game->getPendingResolve()->promptId);
    pay.add_option(0);
    GameEventStorage ges;
    ResponseContainer rc2(0);
    ASSERT_EQ(players[1]->cmdPromptResponse(pay, rc2, ges), Response::RespOk);
    EXPECT_EQ(lifeOf(players[0]), life) << "they said they paid (by hand): nothing is deducted, nothing happens";
}

TEST_F(UnlessPaysTest, SwitchedHappensOnlyWhenPaid)
{
    startGame();
    place(players[0], "Test Toll", ZoneNames::TABLE);
    ASSERT_EQ(drawCmd(players[1], 1), Response::RespOk);
    Server_Card *offer = offers(players[0])[0];
    const int life = lifeOf(players[0]);
    ASSERT_EQ(resolveCmd(players[0], offer), Response::RespOk);
    Command_PromptResponse decline;
    decline.set_prompt_id(game->getPendingResolve()->promptId);
    decline.add_option(1);
    GameEventStorage ges;
    ResponseContainer rc2(0);
    ASSERT_EQ(players[1]->cmdPromptResponse(decline, rc2, ges), Response::RespOk);
    EXPECT_EQ(lifeOf(players[0]), life);
}

TEST_F(UnlessPaysTest, CancelOrTimeoutLeavesTheTriggerOnTheStack)
{
    startGame();
    place(players[0], "Test Tithe", ZoneNames::TABLE);
    ASSERT_EQ(drawCmd(players[1], 1), Response::RespOk);
    Server_Card *offer = offers(players[0])[0];
    const int life = lifeOf(players[0]);
    ASSERT_EQ(resolveCmd(players[0], offer), Response::RespOk);
    Command_PromptResponse cancel;
    cancel.set_prompt_id(game->getPendingResolve()->promptId);
    cancel.set_cancel(true);
    GameEventStorage ges;
    ResponseContainer rc2(0);
    ASSERT_EQ(players[0]->cmdPromptResponse(cancel, rc2, ges), Response::RespOk);
    EXPECT_EQ(game->getPendingResolve(), nullptr);
    EXPECT_EQ(offers(players[0]).size(), 1) << "still there for the players to settle";
    EXPECT_EQ(lifeOf(players[0]), life);
}

TEST_F(UnlessPaysTest, AutomationOffAutomatesNothing)
{
    startGame(false);
    place(players[0], "Test Tithe", ZoneNames::TABLE);
    ASSERT_EQ(drawCmd(players[1], 1), Response::RespOk);
    EXPECT_TRUE(offers(players[0]).isEmpty());
}

TEST_F(UnlessPaysTest, PayerIsTheCasterForYou)
{
    startGame();
    Server_Card *spell = place(players[0], "Test Tax", ZoneNames::STACK);
    ASSERT_NE(spell, nullptr);
    ASSERT_EQ(resolveCmd(players[0], spell), Response::RespOk);
    const PendingResolve *pending = game->getPendingResolve();
    ASSERT_NE(pending, nullptr);
    EXPECT_EQ(pending->responderId, players[0]->getPlayerId());
    EXPECT_EQ(pending->spec.options.size(), 2);
}

TEST_F(UnlessPaysTest, UnsupportedCostStaysManual)
{
    startGame();
    Server_Card *spell = place(players[0], "Test Hard", ZoneNames::STACK);
    ASSERT_NE(spell, nullptr);
    const int life = lifeOf(players[0]);
    ASSERT_NE(resolveCmd(players[0], spell), Response::RespOk);
    EXPECT_EQ(game->getPendingResolve(), nullptr);
    EXPECT_EQ(lifeOf(players[0]), life);
}

TEST_F(UnlessPaysTest, CounterUnlessTheSpellsControllerDeclines)
{
    startGame();
    Server_Card *victim = place(players[1], "Test Insight", ZoneNames::STACK);
    Server_Card *leak = place(players[0], "Test Leak", ZoneNames::STACK);
    ASSERT_NE(victim, nullptr);
    ASSERT_NE(leak, nullptr);
    ASSERT_EQ(stackArrowCmd(players[0], leak, players[1], victim), Response::RespOk);
    ASSERT_EQ(resolveCmd(players[0], leak), Response::RespOk);
    const PendingResolve *pending = game->getPendingResolve();
    ASSERT_NE(pending, nullptr);
    EXPECT_EQ(pending->spec.kind, PromptSpec::UnlessPay);
    EXPECT_EQ(pending->responderId, players[1]->getPlayerId()) << "the countered spell's controller answers";
    EXPECT_EQ(countIn(players[1], ZoneNames::STACK, "Test Insight"), 1) << "nothing happens before the answer";

    Command_PromptResponse decline;
    decline.set_prompt_id(pending->promptId);
    decline.add_option(1);
    GameEventStorage ges;
    ResponseContainer rc2(0);
    ASSERT_EQ(players[1]->cmdPromptResponse(decline, rc2, ges), Response::RespOk);
    EXPECT_EQ(game->getPendingResolve(), nullptr);
    EXPECT_EQ(countIn(players[1], ZoneNames::STACK, "Test Insight"), 0);
    EXPECT_EQ(countIn(players[1], ZoneNames::GRAVE, "Test Insight"), 1) << "declined: countered";
    EXPECT_EQ(countIn(players[0], ZoneNames::GRAVE, "Test Leak"), 1);
}

TEST_F(UnlessPaysTest, CounterUnlessPayingSpendsTheManaAndKeepsTheSpell)
{
    startGame();
    Server_Card *victim = place(players[1], "Test Insight", ZoneNames::STACK);
    Server_Card *leak = place(players[0], "Test Leak", ZoneNames::STACK);
    ASSERT_EQ(stackArrowCmd(players[0], leak, players[1], victim), Response::RespOk);
    const int green = ManaTapper::counterIdFor(players[1], QLatin1Char('G'));
    ASSERT_GE(green, 0);
    EXPECT_TRUE(players[1]->getCounters().value(green)->setCount(4));

    ASSERT_EQ(resolveCmd(players[0], leak), Response::RespOk);
    ASSERT_NE(game->getPendingResolve(), nullptr);
    Command_PromptResponse pay;
    pay.set_prompt_id(game->getPendingResolve()->promptId);
    pay.add_option(0);
    GameEventStorage ges;
    ResponseContainer rc2(0);
    ASSERT_EQ(players[1]->cmdPromptResponse(pay, rc2, ges), Response::RespOk);
    EXPECT_EQ(game->getPendingResolve(), nullptr);
    EXPECT_EQ(countIn(players[1], ZoneNames::STACK, "Test Insight"), 1) << "paid: not countered";
    EXPECT_EQ(players[1]->getCounters().value(green)->getCount(), 1);
    EXPECT_EQ(countIn(players[0], ZoneNames::GRAVE, "Test Leak"), 1) << "the counterspell still resolves";

    Command_UndoResolve undo;
    GameEventStorage undoGes;
    EXPECT_EQ(players[0]->cmdUndoResolve(undo, rc2, undoGes), Response::RespOk);
    EXPECT_EQ(players[1]->getCounters().value(green)->getCount(), 4) << "one undo unit: the mana comes back";
}

TEST_F(UnlessPaysTest, CounterUnlessWithoutAutomationAsksNothing)
{
    startGame(false);
    Server_Card *victim = place(players[1], "Test Insight", ZoneNames::STACK);
    Server_Card *leak = place(players[0], "Test Leak", ZoneNames::STACK);
    ASSERT_EQ(stackArrowCmd(players[0], leak, players[1], victim), Response::RespOk);
    resolveCmd(players[0], leak);
    EXPECT_EQ(game->getPendingResolve(), nullptr);
    EXPECT_EQ(countIn(players[1], ZoneNames::STACK, "Test Insight"), 1);
}

} // namespace
