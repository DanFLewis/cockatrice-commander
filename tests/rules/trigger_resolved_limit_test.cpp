#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/trigger_spec.h>

using namespace rules;

namespace
{
TriggerSpec specOf(const QString &line)
{
    return TriggerSpec::parse(ScriptAbility::parse(line));
}
} // namespace

TEST(TriggerResolvedLimit, ParsesAndIsSupported)
{
    const TriggerSpec spec = specOf("Mode$ ChangesZone | Destination$ Battlefield | ValidCard$ Dinosaur.YouCtrl | "
                                    "TriggerZones$ Battlefield | ResolvedLimit$ 1 | OptionalDecider$ You | Execute$ X");
    EXPECT_EQ(spec.resolvedLimit, 1);
    EXPECT_TRUE(spec.supported());
}

TEST(TriggerResolvedLimit, BadValueStaysManual)
{
    const TriggerSpec spec = specOf("Mode$ ChangesZone | Destination$ Battlefield | ValidCard$ Card | "
                                    "ResolvedLimit$ lots | Execute$ X");
    EXPECT_EQ(spec.resolvedLimit, 0);
    EXPECT_TRUE(spec.unsupported.contains("trigger-param:ChangesZone.ResolvedLimit"));
}

TEST(TriggerResolvedLimit, KeyIsDisjointFromActivationKey)
{
    EXPECT_NE(TriggerSpec::resolvedKey(3), TriggerSpec::activationKey(3));
    EXPECT_GT(TriggerSpec::resolvedKey(0), TriggerSpec::activationKey(99999));
}

