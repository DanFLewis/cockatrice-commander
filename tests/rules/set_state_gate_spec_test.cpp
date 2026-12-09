// Activated SetState with CheckSVar$ / SVarCompare$, and Count$NonCombatDamageThisTurn.
#include <gtest/gtest.h>
#include <libcockatrice/rules/count_expr.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/rules/turn_history.h>

using rules::BoardView;
using rules::CountExpr;
using rules::ScriptAbility;

namespace
{
const QString kCount = QStringLiteral("Count$NonCombatDamageThisTurn Card.Red+YouCtrl Any");

QStringList check(const QString &line, const QString &count)
{
    const QMap<QString, QString> svars = {{"X", count}};
    return rules::checkAbilityLink(ScriptAbility::parse(line), false, &svars);
}
} // namespace

TEST(SetStateGate, ActivatedConditionIsSupportedOnlyWhenMeasurable)
{
    const QString line =
        "AB$ SetState | Cost$ 2 R T | CheckSVar$ X | SVarCompare$ GE4 | Defined$ Self | Mode$ Transform";
    EXPECT_EQ(check(line, kCount), QStringList{});
    EXPECT_FALSE(check(line, "Count$NoSuchThing").isEmpty());
    // Without the face's SVars nothing can be said about the count.
    EXPECT_FALSE(rules::checkAbilityLink(ScriptAbility::parse(line)).isEmpty());
    // Nothing reads CheckSVar$ on a sub-ability.
    EXPECT_FALSE(check("DB$ SetState | CheckSVar$ X | Defined$ Self | Mode$ Transform", kCount).isEmpty());
}

TEST(SetStateGate, CountsNoncombatDamageByMatchingSources)
{
    const CountExpr expr = CountExpr::parseAmount(kCount, {});
    ASSERT_TRUE(expr.isSupported()) << expr.unsupported.join(';').toStdString();
    BoardView board;
    EXPECT_EQ(expr.evaluate(board), std::nullopt); // no history kept

    auto history = std::make_shared<rules::TurnHistory>();
    rules::CardFacts red;
    red.typesKnown = true;
    red.colorsKnown = true;
    red.colors = QStringList{QStringLiteral("Red")};
    rules::CardFacts blue = red;
    blue.colors = QStringList{QStringLiteral("Blue")};
    history->addNonCombatDamage({1, 3, red});
    history->addNonCombatDamage({1, 5, blue});
    history->addNonCombatDamage({2, 7, red});
    board.turnHistory = history;
    board.viewerId = 1;
    EXPECT_EQ(expr.evaluate(board), 3);

    EXPECT_FALSE(CountExpr::parseAmount("Count$NonCombatDamageThisTurn Card.Red Opponent", {}).isSupported());
}
