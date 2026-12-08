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

TEST(ValidSelectorPlayerProps, MixedPlayerAlternativeParsesAndNeverMatchesACard)
{
    const ValidSelector s = ValidSelector::parse("Creature,Player");
    EXPECT_TRUE(s.isSupported());
    EXPECT_TRUE(s.hasPlayerAlternative());
    EXPECT_EQ(s.matches(creature()), Match::Yes);
    CardFacts land;
    land.typesKnown = true;
    land.types = {"Land"};
    land.tokenKnown = true;
    EXPECT_EQ(s.matches(land), Match::No);
    EXPECT_TRUE(ValidSelector::parse("Permanent.YouCtrl,You").isSupported());
    EXPECT_TRUE(ValidSelector::parse("Permanent,Opponent").hasPlayerAlternative());
}

TEST(ValidSelectorPlayerProps, PlayerWordsAloneStayUnsupportedAsCardSelectors)
{
    EXPECT_FALSE(ValidSelector::parse("Player").isSupported());
    EXPECT_FALSE(ValidSelector::parse("You").isSupported());
    EXPECT_FALSE(ValidSelector::parse("Player.Other").isSupported());
    EXPECT_FALSE(ValidSelector::parse("Creature").hasPlayerAlternative());
}
