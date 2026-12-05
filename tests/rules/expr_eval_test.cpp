// Amount expressions the server evaluates at resolve time. SVars below are made up in Forge's syntax.

#include <QMap>
#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/count_expr.h>
#include <libcockatrice/rules/token_effect.h>

using namespace rules;

namespace
{
std::optional<int> eval(const char *amount, const QMap<QString, QString> &svars, const BoardView &board = {})
{
    const CountExpr expr = CountExpr::parseAmount(QString::fromUtf8(amount), svars);
    if (!expr.isSupported()) {
        return std::nullopt;
    }
    return expr.evaluate(board);
}
} // namespace

TEST(ExprEval, SourcePowerAndToughness)
{
    BoardView board;
    board.sourcePower = 4;
    board.sourceToughness = 5;
    const QMap<QString, QString> svars = {{"X", "Count$CardPower"}, {"Y", "Count$CardToughness/Plus.1"}};
    EXPECT_EQ(eval("X", svars, board), 4);
    EXPECT_EQ(eval("Y", svars, board), 6);
    EXPECT_EQ(eval("X", svars), std::nullopt); // power unknown: stays manual
}

TEST(ExprEval, LifeTotal)
{
    BoardView board;
    board.yourLife = 17;
    const QMap<QString, QString> svars = {{"X", "Count$YourLifeTotal/HalfDown"}};
    EXPECT_EQ(eval("X", svars, board), 8);
    EXPECT_EQ(eval("X", svars), std::nullopt);
}

TEST(ExprEval, NegativeAndPositiveSigns)
{
    BoardView board;
    board.sourcePower = 3;
    const QMap<QString, QString> svars = {{"X", "Count$CardPower"}};
    EXPECT_EQ(eval("-X", svars, board), -3);
    EXPECT_EQ(eval("+X", svars, board), 3);
    EXPECT_EQ(eval("-Count$CardPower/Plus.1", svars, board), -4);
    EXPECT_FALSE(CountExpr::parseAmount("-Y", svars).isSupported());        // unknown SVar
}

TEST(ExprEval, Compare)
{
    BoardView board;
    board.yourLife = 7;
    const QMap<QString, QString> svars = {{"Y", "Count$YourLifeTotal"},
                                          {"A", "Count$Compare Y GE5.3.1"},
                                          {"B", "Count$Compare Y LT5.3.1"},
                                          {"C", "Count$Compare Y EQ7.2.0"},
                                          {"D", "Count$Compare Z GE1.1.0"}};
    EXPECT_EQ(eval("A", svars, board), 3);
    EXPECT_EQ(eval("B", svars, board), 1);
    EXPECT_EQ(eval("C", svars, board), 2);
    EXPECT_EQ(eval("D", svars, board), std::nullopt); // Z is not an SVar
}

TEST(ExprEval, ArithmeticOnSVars)
{
    BoardView board;
    board.sourcePower = 5;
    const QMap<QString, QString> svars = {{"X", "Count$CardPower/Times.2/Plus.1"}, {"Z", "Count$CardPower/Minus.2"}};
    EXPECT_FALSE(CountExpr::parseAmount("X", svars).isSupported()); // chained math stays manual
    EXPECT_EQ(eval("Z", svars, board), 3);
}

TEST(ExprEval, TokenAmountExpressionNeedsSVars)
{
    const ScriptAbility token = ScriptAbility::parse("DB$ Token | TokenScript$ b_1_1_test | TokenAmount$ X");
    EXPECT_FALSE(TokenEffect::parse(token).unsupported.isEmpty());
    const QMap<QString, QString> svars = {{"X", "Count$YourLifeTotal"}};
    const TokenEffect effect = TokenEffect::parse(token, &svars);
    EXPECT_TRUE(effect.unsupported.isEmpty());
    EXPECT_EQ(effect.amountExpr, "X");
    const QMap<QString, QString> bad = {{"X", "Count$Devotion.Red"}};
    EXPECT_FALSE(TokenEffect::parse(token, &bad).unsupported.isEmpty());
}

TEST(ExprEval, RememberedAndTargetedLists)
{
    CardFacts a, b;
    a.powerKnown = b.powerKnown = true;
    a.power = 3;
    b.power = 4;
    a.toughness = 1;
    b.toughness = 2;
    a.cmcKnown = b.cmcKnown = true;
    a.cmc = 2;
    b.cmc = 5;
    BoardView board;
    const QMap<QString, QString> svars = {{"A", "Remembered$Amount"},       {"P", "Remembered$CardPower"},
                                          {"M", "Remembered$CardManaCost"}, {"S", "Count$RememberedSize/Twice"},
                                          {"T", "Targeted$CardToughness"}};
    EXPECT_EQ(eval("A", svars, board), std::nullopt); // no earlier link remembered anything: manual
    board.remembered = QList<CardFacts>{a, b};
    EXPECT_EQ(eval("A", svars, board), 2);
    EXPECT_EQ(eval("P", svars, board), 7);
    EXPECT_EQ(eval("M", svars, board), 7);
    EXPECT_EQ(eval("S", svars, board), 4);
    EXPECT_EQ(eval("T", svars, board), std::nullopt);
    board.targetedCard = b;
    EXPECT_EQ(eval("T", svars, board), 2);
    EXPECT_TRUE(CountExpr::parseAmount("T", svars).usesTarget());
    board.remembered = QList<CardFacts>{CardFacts{}};
    EXPECT_EQ(eval("P", svars, board), std::nullopt); // a card of unknown power
}

TEST(ExprEval, CountersPlayersAndHands)
{
    BoardView board;
    const QMap<QString, QString> svars = {{"C", "Count$CardCounters.P1P1"}, {"O", "PlayerCountOpponents$Amount/Plus.1"},
                                          {"H", "TargetedPlayer$CardsInHand"}, {"Y", "Count$CardsInYourHand"}};
    EXPECT_EQ(eval("C", svars, board), std::nullopt);
    board.sourceCounters = QMap<QString, int>{{"P1P1", 3}};
    EXPECT_EQ(eval("C", svars, board), 3);
    board.opponentCount = 2;
    EXPECT_EQ(eval("O", svars, board), 3);
    EXPECT_EQ(eval("H", svars, board), std::nullopt);
    board.targetPlayerHand = 5;
    EXPECT_EQ(eval("H", svars, board), 5);
    board.yourHandSize = 4;
    EXPECT_EQ(eval("Y", svars, board), 4);
}

TEST(ExprEval, GreatestOfSelection)
{
    CardFacts a, b, c;
    for (CardFacts *f : {&a, &b, &c}) {
        f->youControl = true;
        f->typesKnown = true;
        f->types = {"Creature"};
        f->powerKnown = true;
    }
    a.power = 2;
    b.power = 6;
    c.types = {"Land"};
    c.power = 9;
    BoardView board;
    board.battlefield = {a, b, c};
    const QMap<QString, QString> svars = {{"X", "Count$Valid Creature.YouCtrl$GreatestCardPower"}};
    EXPECT_EQ(eval("X", svars, board), 6);
}
