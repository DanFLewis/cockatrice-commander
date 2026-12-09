// Draw Defined$ TriggeredPlayer on the trigger modes that name an event player.

#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/script_support.h>

using namespace rules;

static CardFace faceWith(const QString &trigger, const QString &draw)
{
    CardFace f;
    f.triggers.append(ScriptAbility::parse(trigger));
    f.svars.insert("TrigDraw", draw);
    return f;
}

TEST(DrawTriggeredPlayer, EachPlayersDrawStep)
{
    CardFace f = faceWith("Mode$ Phase | Phase$ Draw | ValidPlayer$ Player | TriggerZones$ Battlefield | Execute$ TrigDraw",
                          "DB$ Draw | Defined$ TriggeredPlayer");
    EXPECT_TRUE(checkSupport(f).abilities[0].supported);
}

TEST(DrawTriggeredPlayer, YourOwnStepAndCount)
{
    CardFace f = faceWith(
        "Mode$ Phase | Phase$ Draw | ValidPlayer$ You | TriggerZones$ Battlefield | Execute$ TrigDraw",
        "DB$ Draw | Defined$ TriggeredPlayer | NumCards$ 2");
    const auto r = checkSupport(f).abilities[0];
    EXPECT_TRUE(r.supported) << qPrintable(r.reasons.join(","));
}

TEST(DrawTriggeredPlayer, ScryEventPlayer)
{
    CardFace f = faceWith("Mode$ Scry | ValidPlayer$ Player | TriggerZones$ Battlefield | Execute$ TrigDraw",
                          "DB$ Draw | Defined$ TriggeredPlayer");
    const auto r = checkSupport(f).abilities[0];
    EXPECT_TRUE(r.supported) << qPrintable(r.reasons.join(","));
}

TEST(DrawTriggeredPlayer, NeedsAPlayerEvent)
{
    CardFace f = faceWith("Mode$ ChangesZone | Origin$ Any | Destination$ Battlefield | ValidCard$ Card.Self | "
                          "Execute$ TrigDraw",
                          "DB$ Draw | Defined$ TriggeredPlayer");
    EXPECT_FALSE(checkSupport(f).abilities[0].supported);
}
