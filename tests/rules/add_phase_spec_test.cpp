/** @file add_phase_spec_test.cpp
 *  @brief Tests for `DB$/SP$ AddPhase` (API-ADD-PHASE) support checks: which `ExtraPhase$`/`AfterPhase$`/
 *         `FollowedBy$` names, `NumPhases$` amounts and `ConditionPlayerTurn$` values are automated, and that
 *         `ExtraPhaseDelayedTrigger$` stays manual.
 *  @ingroup Tests
 */

#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/script_support.h>

using rules::checkAbilityLink;
using rules::ScriptAbility;

TEST(AddPhaseSpecTest, SupportedShapesPass)
{
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ AddPhase | ExtraPhase$ Combat | AfterPhase$ EndCombat")),
              QStringList{});
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ AddPhase | ExtraPhase$ Upkeep | AfterPhase$ EndCombat | "
                                                     "NumPhases$ 1")),
              QStringList{});
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ AddPhase | ExtraPhase$ Combat | AfterPhase$ EndCombat | "
                                                     "FollowedBy$ Main2")),
              QStringList{});
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ AddPhase | ExtraPhase$ Combat | "
                                                     "ConditionPlayerTurn$ True")),
              QStringList{});
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("SP$ AddPhase | ExtraPhase$ Main2")), QStringList{});
}

TEST(AddPhaseSpecTest, MissingOrUnknownExtraPhaseIsRefused)
{
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("DB$ AddPhase | AfterPhase$ EndCombat")).isEmpty());
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("DB$ AddPhase | ExtraPhase$ Bogus")).isEmpty());
}

TEST(AddPhaseSpecTest, UnknownAfterPhaseOrFollowedByIsRefused)
{
    EXPECT_FALSE(
        checkAbilityLink(ScriptAbility::parse("DB$ AddPhase | ExtraPhase$ Combat | AfterPhase$ Bogus")).isEmpty());
    EXPECT_FALSE(
        checkAbilityLink(ScriptAbility::parse("DB$ AddPhase | ExtraPhase$ Combat | FollowedBy$ Bogus")).isEmpty());
}

TEST(AddPhaseSpecTest, NonIntegerNumPhasesWithoutSvarsIsRefused)
{
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("DB$ AddPhase | ExtraPhase$ Combat | NumPhases$ X")).isEmpty());
}

TEST(AddPhaseSpecTest, NumPhasesComputableSvarIsSupported)
{
    const QMap<QString, QString> svars{{"X", "Count$Valid Creature.YouCtrl"}};
    EXPECT_EQ(checkAbilityLink(ScriptAbility::parse("DB$ AddPhase | ExtraPhase$ Combat | NumPhases$ X"), false,
                                &svars),
              QStringList{});
}

TEST(AddPhaseSpecTest, UnrecognizedConditionPlayerTurnValueIsRefused)
{
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("DB$ AddPhase | ExtraPhase$ Combat | "
                                                        "ConditionPlayerTurn$ Maybe"))
                     .isEmpty());
}

TEST(AddPhaseSpecTest, ExtraPhaseDelayedTriggerStaysManual)
{
    EXPECT_FALSE(checkAbilityLink(ScriptAbility::parse("DB$ AddPhase | ExtraPhase$ Combat | "
                                                        "ExtraPhaseDelayedTrigger$ DBDelTrig"))
                     .isEmpty());
}
