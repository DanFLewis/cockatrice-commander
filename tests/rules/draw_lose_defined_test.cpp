// Draw Defined$ TargetedAndYou and LoseLife Defined$ TriggeredCardController on draw/discard triggers.

#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/script_support.h>

using namespace rules;

TEST(DrawLoseDefined, TargetedAndYouNeedsATarget)
{
    CardFace tgt;
    tgt.abilities.append(ScriptAbility::parse(
        "AB$ Draw | Cost$ 1 T | ValidTgts$ Opponent | Defined$ TargetedAndYou | NumCards$ 2"));
    EXPECT_TRUE(checkSupport(tgt).abilities[0].supported);

    CardFace none;
    none.abilities.append(ScriptAbility::parse("AB$ Draw | Cost$ 1 T | Defined$ TargetedAndYou | NumCards$ 2"));
    EXPECT_FALSE(checkSupport(none).abilities[0].supported);
}

TEST(DrawLoseDefined, TriggeredCardControllerOnDrawnAndDiscarded)
{
    CardFace drawn;
    drawn.triggers.append(ScriptAbility::parse(
        "Mode$ Drawn | ValidCard$ Card.OppCtrl | TriggerZones$ Battlefield | Execute$ TrigLose"));
    drawn.svars.insert("TrigLose", "DB$ LoseLife | Defined$ TriggeredCardController | LifeAmount$ 2");
    EXPECT_TRUE(checkSupport(drawn).abilities[0].supported);

    CardFace discarded;
    discarded.triggers.append(ScriptAbility::parse(
        "Mode$ Discarded | ValidCard$ Card.OppOwn | TriggerZones$ Battlefield | Execute$ TrigLose"));
    discarded.svars.insert("TrigLose", "DB$ LoseLife | Defined$ TriggeredCardController | LifeAmount$ 2");
    EXPECT_TRUE(checkSupport(discarded).abilities[0].supported);
}
