#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/count_expr.h>
#include <libcockatrice/rules/script_support.h>

using namespace rules;

namespace
{

QStringList reasonsFor(const QString &text)
{
    const CardScript script = CardScript::parse(text);
    const FaceSupport support = checkSupport(script.faces.first());
    for (const AbilitySupport &line : support.abilities) {
        if (line.source.startsWith(QLatin1String("T:"))) {
            return line.reasons;
        }
    }
    return {};
}

QString phaseCard(const QString &trigger, const QString &svar)
{
    return QStringLiteral("Name:T\nManaCost:1\nTypes:Enchantment\n") + trigger +
           QStringLiteral("\nSVar:Go:DB$ GainLife | LifeAmount$ 1\nSVar:X:") + svar + QLatin1Char('\n');
}

} // namespace

TEST(PhaseGateMeasure, TriggeredPlayerCountsParseAndReadTheBoard)
{
    const CountExpr hand = CountExpr::parseAmount(QStringLiteral("TriggeredPlayer$CardsInHand"), {});
    ASSERT_TRUE(hand.isSupported());
    EXPECT_TRUE(hand.usesTriggeredPlayer());
    const CountExpr life = CountExpr::parseAmount(QStringLiteral("TriggeredPlayer$LifeTotal"), {});
    ASSERT_TRUE(life.isSupported());

    BoardView board;
    EXPECT_FALSE(hand.evaluate(board).has_value()) << "unfilled: unknown";
    board.triggeredPlayerHand = 4;
    board.triggeredPlayerLife = 17;
    EXPECT_EQ(hand.evaluate(board), 4);
    EXPECT_EQ(life.evaluate(board), 17);
    EXPECT_FALSE(CountExpr::parseAmount(QStringLiteral("Number$3"), {}).usesTriggeredPlayer());
}

TEST(PhaseGateMeasure, PhaseGateOnTheTurnPlayersHandIsAutomated)
{
    const QStringList reasons = reasonsFor(phaseCard(
        QStringLiteral("T:Mode$ Phase | Phase$ Upkeep | ValidPlayer$ Player | TriggerZones$ Battlefield | Execute$ Go | "
                       "CheckSVar$ X | SVarCompare$ GE1"),
        QStringLiteral("TriggeredPlayer$CardsInHand")));
    EXPECT_FALSE(reasons.contains(QStringLiteral("trigger-param:Phase.CheckSVar"))) << reasons.join(",").toStdString();
}

TEST(PhaseGateMeasure, OtherEventsKeepTheTriggeredPlayerGateManual)
{
    const QStringList reasons = reasonsFor(phaseCard(
        QStringLiteral("T:Mode$ ChangesZone | Origin$ Any | Destination$ Battlefield | ValidCard$ Creature | "
                       "TriggerZones$ Battlefield | Execute$ Go | CheckSVar$ X | SVarCompare$ GE1"),
        QStringLiteral("TriggeredPlayer$CardsInHand")));
    EXPECT_TRUE(reasons.contains(QStringLiteral("trigger-param:ChangesZone.CheckSVar"))) << reasons.join(",").toStdString();
}
