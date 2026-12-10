/** @file count_player_stats_test.cpp
 *  @brief Count expressions over players' public numbers and the monarch.
 *  @ingroup Tests
 */

#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/count_expr.h>
#include <libcockatrice/rules/script_support.h>

namespace
{

rules::BoardView board()
{
    rules::BoardView view;
    rules::PlayerStats you;
    you.you = true;
    you.life = 10;
    you.hand = 7;
    you.library = 30;
    you.counters.insert("energy", 4);
    rules::PlayerStats a;
    a.life = 25;
    a.hand = 2;
    a.graveyard = 5;
    a.counters.insert("poison", 3);
    rules::PlayerStats b;
    b.life = 15;
    b.hand = 6;
    b.graveyard = 1;
    view.playerStats = {you, a, b};
    view.youAreMonarch = true;
    return view;
}

std::optional<int> eval(const char *text, const rules::BoardView &view)
{
    const rules::CountExpr expr = rules::CountExpr::parse(QString::fromLatin1(text), {});
    EXPECT_TRUE(expr.isSupported()) << text;
    return expr.evaluate(view);
}

} // namespace

TEST(CountPlayerStats, ComparesPlayers)
{
    const rules::BoardView view = board();
    EXPECT_EQ(eval("PlayerCountOpponents$HighestCardsInHand", view), 6);
    EXPECT_EQ(eval("PlayerCountOpponents$LowestLifeTotal", view), 15);
    EXPECT_EQ(eval("PlayerCountPlayers$LowestLifeTotal", view), 10);
    EXPECT_EQ(eval("PlayerCountRegisteredOpponents$HighestCardsInGraveyard", view), 5);
    EXPECT_EQ(eval("PlayerCountOpponents$HighestCounters.Poison", view), 3);
}

TEST(CountPlayerStats, YourNumbersAndMonarch)
{
    const rules::BoardView view = board();
    EXPECT_EQ(eval("Count$YourCountersEnergy", view), 4);
    EXPECT_EQ(eval("Count$YourCountersExperience", view), 0);
    EXPECT_EQ(eval("Count$ValidLibrary Card.YouOwn", view), 30);
    EXPECT_EQ(eval("Count$Monarch.3.1", view), 3);
}

TEST(CountPlayerStats, UnfilledStaysUnknown)
{
    const rules::BoardView empty;
    EXPECT_FALSE(eval("PlayerCountOpponents$HighestCardsInHand", empty).has_value());
    EXPECT_FALSE(eval("Count$YourCountersEnergy", empty).has_value());
    EXPECT_FALSE(eval("Count$Monarch.3.1", empty).has_value());
    EXPECT_FALSE(rules::CountExpr::parse(QStringLiteral("Count$ValidLibrary Land.YouCtrl"), {}).isSupported());
}

TEST(CountPlayerStats, HighestAnyLifeLost)
{
    rules::BoardView view;
    EXPECT_FALSE(eval("PlayerCountDefinedRegistered$HighestLifeLostThisTurn", view).has_value());

    auto history = std::make_shared<rules::TurnHistory>();
    view.turnHistory = history;
    view.viewerId = 0;
    view.opponentIds = {1, 2};
    EXPECT_EQ(eval("PlayerCountDefinedRegistered$HighestLifeLostThisTurn", view), 0);
    EXPECT_EQ(eval("PlayerCountPlayers$HighestLifeLostThisTurn", view), 0);
    EXPECT_EQ(eval("PlayerCountRegisteredPlayers$HighestLifeLostThisTurn", view), 0);

    // Multiple players losing 2 does not sum to 4.
    history->lifeLost.insert(0, 2);
    history->lifeLost.insert(1, 2);
    EXPECT_EQ(eval("PlayerCountDefinedRegistered$HighestLifeLostThisTurn", view), 2);

    // Controller losing 4 counts for DefinedRegistered, while RegisteredOpponents still sees only opponents.
    history->lifeLost[0] = 4;
    EXPECT_EQ(eval("PlayerCountDefinedRegistered$HighestLifeLostThisTurn", view), 4);
    EXPECT_EQ(eval("PlayerCountRegisteredOpponents$HighestLifeLostThisTurn", view), 2);

    // An eliminated player still recorded in turnHistory (not in opponentIds) also counts.
    history->lifeLost.insert(99, 5);
    EXPECT_EQ(eval("PlayerCountDefinedRegistered$HighestLifeLostThisTurn", view), 5);
}

TEST(CountPlayerStats, TokenForEachPlayerWhoLostLifeIsSupported)
{
    const rules::CardScript script = rules::CardScript::parse(
        "Name:Test Collector\nTypes:Creature\nPT:1/1\n"
        "T:Mode$ Phase | Phase$ End of Turn | ValidPlayer$ You | TriggerZones$ Battlefield | Execute$ TrigToken\n"
        "SVar:TrigToken:DB$ Token | TokenAmount$ X | TokenScript$ c_a_blood_draw\n"
        "SVar:X:PlayerCountPlayers$HasPropertyLostLifeThisTurn\n");
    ASSERT_FALSE(script.faces.isEmpty());
    const rules::FaceSupport support = rules::checkSupport(script.faces.first());
    ASSERT_EQ(support.abilities.size(), 1);
    EXPECT_TRUE(support.abilities.first().supported) << support.abilities.first().reasons.join(',').toStdString();
}
