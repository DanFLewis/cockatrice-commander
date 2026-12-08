/** @file life_static_test.cpp
 *  @brief LifeStatic parsing and the support check for life locks and `AddType$ ChosenType`.
 *  @ingroup Tests
 */

#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/life_static.h>
#include <libcockatrice/rules/mana_ability.h>

using rules::LifeStatic;
using rules::ScriptAbility;

TEST(LifeStaticTest, ReadsWhoAndWhich)
{
    const auto change = LifeStatic::parse(ScriptAbility::parse("Mode$ CantChangeLife | ValidPlayer$ You"));
    EXPECT_TRUE(change.supported());
    EXPECT_TRUE(change.stopsGain && change.stopsLoss);
    EXPECT_EQ(change.players, LifeStatic::You);
    const auto gain = LifeStatic::parse(ScriptAbility::parse("Mode$ CantGainLife | ValidPlayer$ Player"));
    EXPECT_TRUE(gain.supported() && gain.stopsGain && !gain.stopsLoss);
    EXPECT_EQ(gain.players, LifeStatic::Everyone);
    EXPECT_FALSE(LifeStatic::parse(ScriptAbility::parse("Mode$ CantGainLife | ValidPlayer$ Player.IsRemembered")).supported());
    EXPECT_FALSE(LifeStatic::parse(ScriptAbility::parse("Mode$ CantAttack")).present);
}

TEST(LifeStaticTest, ChosenTypeGrantIsRead)
{
    const auto grant = rules::TypeGrant::parse(
        ScriptAbility::parse("Mode$ Continuous | AffectedDefined$ Self | AddType$ ChosenType"));
    EXPECT_TRUE(grant.supported());
    EXPECT_TRUE(grant.chosenType);
    EXPECT_FALSE(rules::TypeGrant::parse(
                     ScriptAbility::parse("Mode$ Continuous | AffectedDefined$ Self | AddType$ ChosenType2"))
                     .supported());
}
