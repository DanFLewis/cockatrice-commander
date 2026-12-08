/** @file count_player_stats_test.cpp
 *  @brief Count expressions over players' public numbers and the monarch.
 *  @ingroup Tests
 */

#include <gtest/gtest.h>
#include <libcockatrice/rules/count_expr.h>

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
