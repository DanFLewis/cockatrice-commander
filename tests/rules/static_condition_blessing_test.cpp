#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/static_condition.h>

using namespace rules;

TEST(StaticConditionBlessing, TenControlledPermanents)
{
    const StaticCondition c = StaticCondition::parse(
        ScriptAbility::parse(QStringLiteral("Mode$ Continuous | Affected$ Card.Self | Condition$ Blessing")));
    ASSERT_TRUE(c.isSupported());
    BoardView board;
    for (int i = 0; i < 9; ++i) {
        CardFacts card;
        card.youControl = true;
        board.battlefield.append(card);
    }
    CardFacts theirs;
    theirs.youControl = false;
    board.battlefield.append(theirs);
    EXPECT_EQ(c.evaluate(c.measure(board, {})), Match::No);
    CardFacts tenth;
    tenth.youControl = true;
    board.battlefield.append(tenth);
    EXPECT_EQ(c.evaluate(c.measure(board, {})), Match::Yes);
}
