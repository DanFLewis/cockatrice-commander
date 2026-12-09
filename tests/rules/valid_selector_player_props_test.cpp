#include <gtest/gtest.h>
#include <libcockatrice/rules/valid_selector.h>

using namespace rules;

namespace
{
CardFacts creature()
{
    CardFacts f;
    f.typesKnown = true;
    f.types = {"Creature"};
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

TEST(ValidSelectorPlayerProps, ControlledByTriggeredDefendingPlayer)
{
    CardFacts c = creature();
    EXPECT_EQ(test("Creature.ControlledBy TriggeredDefendingPlayer", c), Match::Unknown);
    c.triggeredDefenderKnown = true;
    EXPECT_EQ(test("Creature.ControlledBy TriggeredDefendingPlayer", c), Match::No);
    c.controlledByTriggeredDefender = true;
    EXPECT_EQ(test("Creature.ControlledBy TriggeredDefendingPlayer", c), Match::Yes);
}

TEST(ValidSelectorPlayerProps, ControlledByTriggeredPlayer)
{
    CardFacts c = creature();
    EXPECT_EQ(test("Creature.ControlledBy TriggeredPlayer", c), Match::Unknown);
    c.triggeredPlayerKnown = true;
    EXPECT_EQ(test("Creature.ControlledBy TriggeredPlayer", c), Match::No);
    c.controlledByTriggeredPlayer = true;
    EXPECT_EQ(test("Creature.ControlledBy TriggeredPlayer", c), Match::Yes);
}

TEST(ValidSelectorPlayerProps, ControlledByRemembered)
{
    CardFacts c = creature();
    EXPECT_EQ(test("Creature.ControlledBy Remembered", c), Match::Unknown);
    c.rememberedPlayerKnown = true;
    EXPECT_EQ(test("Creature.ControlledBy Remembered", c), Match::No);
    c.controlledByRememberedPlayer = true;
    EXPECT_EQ(test("Creature.ControlledBy Remembered", c), Match::Yes);
}

TEST(ValidSelectorPlayerProps, Modified)
{
    CardFacts c = creature();
    c.youControl = true;
    EXPECT_EQ(test("Creature.modified+YouCtrl", c), Match::Unknown);
    c.modifiedKnown = true;
    EXPECT_EQ(test("Creature.modified+YouCtrl", c), Match::No);
    EXPECT_EQ(test("Creature.!modified+YouCtrl", c), Match::Yes);
    c.modified = true;
    EXPECT_EQ(test("Creature.modified+YouCtrl", c), Match::Yes);
    EXPECT_EQ(test("Creature.!modified", c), Match::No);
}
