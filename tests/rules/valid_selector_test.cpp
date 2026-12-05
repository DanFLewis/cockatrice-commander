#include <gtest/gtest.h>
#include <libcockatrice/rules/valid_selector.h>

using namespace rules;

namespace
{
CardFacts creature(int power, int toughness, int cmc, const QStringList &keywords = {})
{
    CardFacts f;
    f.typesKnown = true;
    f.types = {"Creature"};
    f.powerKnown = true;
    f.power = power;
    f.toughness = toughness;
    f.cmcKnown = true;
    f.cmc = cmc;
    f.keywordsKnown = true;
    f.keywords = keywords;
    f.tokenKnown = true;
    return f;
}

Match test(const QString &selector, const CardFacts &card)
{
    const ValidSelector s = ValidSelector::parse(selector);
    EXPECT_TRUE(s.isSupported()) << selector.toStdString();
    return s.matches(card);
}
} // namespace

TEST(ValidSelectorNumeric, PowerToughnessCmc)
{
    const CardFacts c = creature(3, 2, 4);
    EXPECT_EQ(test("Creature.powerGE3", c), Match::Yes);
    EXPECT_EQ(test("Creature.powerGE4", c), Match::No);
    EXPECT_EQ(test("Creature.powerLE3", c), Match::Yes);
    EXPECT_EQ(test("Creature.powerLE2", c), Match::No);
    EXPECT_EQ(test("Creature.toughnessGE2+toughnessLE2", c), Match::Yes);
    EXPECT_EQ(test("Creature.toughnessGE3", c), Match::No);
    EXPECT_EQ(test("Creature.cmcLE3", c), Match::No);
    EXPECT_EQ(test("Permanent.cmcGE4+YouCtrl", c), Match::No); // not controlled
}

TEST(ValidSelectorNumeric, UnknownWhenFactMissing)
{
    CardFacts c = creature(3, 2, 4);
    c.powerKnown = false;
    c.cmcKnown = false;
    EXPECT_EQ(test("Creature.powerGE3", c), Match::Unknown);
    EXPECT_EQ(test("Creature.cmcLE3", c), Match::Unknown);
    EXPECT_EQ(test("Creature.powerGE3+untapped", c), Match::Unknown);
    c.tapped = true;
    EXPECT_EQ(test("Creature.powerGE3+untapped", c), Match::No); // a definite No wins
}

TEST(ValidSelectorKeyword, WithAndWithout)
{
    const CardFacts c = creature(1, 1, 1, {"Flying", "Protection:Card.Red"});
    EXPECT_EQ(test("Creature.withFlying", c), Match::Yes);
    EXPECT_EQ(test("Creature.withProtection", c), Match::Yes);
    EXPECT_EQ(test("Creature.withTrample", c), Match::No);
    EXPECT_EQ(test("Creature.withoutFlying", c), Match::No);
    EXPECT_EQ(test("Creature.withoutTrample", c), Match::Yes);
    CardFacts unknown = c;
    unknown.keywordsKnown = false;
    EXPECT_EQ(test("Creature.withFlying", unknown), Match::Unknown);
}

TEST(ValidSelectorKeyword, CounterFormsStayUnsupported)
{
    EXPECT_FALSE(ValidSelector::parse("Creature.withCounterP1P1").isSupported());
    EXPECT_FALSE(ValidSelector::parse("Creature.cmcEQ3").isSupported());
}

TEST(ValidSelectorState, AttackingBlockingTokenTapped)
{
    CardFacts c = creature(1, 1, 1);
    EXPECT_EQ(test("Creature.attacking", c), Match::No);
    c.attacking = true;
    EXPECT_EQ(test("Creature.attacking", c), Match::Yes);
    EXPECT_EQ(test("Creature.blocking", c), Match::Unknown); // combat state not known
    c.blockingKnown = true;
    EXPECT_EQ(test("Creature.blocking", c), Match::No);
    c.blocking = true;
    EXPECT_EQ(test("Creature.blocking", c), Match::Yes);
    EXPECT_EQ(test("Creature.nonToken", c), Match::Yes);
    EXPECT_EQ(test("Creature.!token", c), Match::Yes);
    EXPECT_EQ(test("Creature.token", c), Match::No);
    c.isToken = true;
    EXPECT_EQ(test("Creature.nonToken", c), Match::No);
    EXPECT_EQ(test("Creature.!token", c), Match::No);
    EXPECT_EQ(test("Creature.token", c), Match::Yes);
    c.tokenKnown = false;
    EXPECT_EQ(test("Creature.nonToken", c), Match::Unknown);
    EXPECT_EQ(test("Creature.!token", c), Match::Unknown);
    EXPECT_EQ(test("Creature.token", c), Match::Unknown);
    c.tapped = true;
    EXPECT_EQ(test("Creature.tapped", c), Match::Yes);
    EXPECT_EQ(test("Creature.untapped", c), Match::No);
}

TEST(ValidSelectorTest, IsCommander)
{
    CardFacts c = creature(2, 2, 3);
    c.youControl = true;
    c.commanderKnown = true;
    c.isCommander = true;
    EXPECT_EQ(test("Creature.IsCommander", c), Match::Yes);
    EXPECT_EQ(test("Creature.IsNotCommander", c), Match::No);
    EXPECT_EQ(test("Creature.IsCommander+YouCtrl+nonToken", c), Match::Yes);
    EXPECT_EQ(test("Creature.IsCommander+OppCtrl", c), Match::No);
    c.isCommander = false;
    EXPECT_EQ(test("Creature.IsCommander", c), Match::No);
    EXPECT_EQ(test("Creature.IsNotCommander", c), Match::Yes);
    c.commanderKnown = false;
    EXPECT_EQ(test("Creature.IsCommander", c), Match::Unknown);
    EXPECT_EQ(test("Creature.IsNotCommander", c), Match::Unknown);
    EXPECT_TRUE(ValidSelector::parse("Permanent.IsCommander+YouOwn").unsupported.isEmpty());
    EXPECT_FALSE(ValidSelector::parse("Creature.IsCommander+Bogus").isSupported());
}
