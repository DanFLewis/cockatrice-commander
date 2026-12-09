// Untap's UntapType$ reading `ControlledBy TriggeredPlayer` ("that player untaps up to N permanents they control"):
// the ValidSelector prop reads an offered trigger's event player, so the whole chain is supported once wrapped in
// a trigger that supplies one, and stays manual (behind `defined:Untap.TriggeredPlayer`) with no trigger around it.

#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/script_support.h>

using namespace rules;

static CardFace faceWith(const QString &trigger, const QString &untap)
{
    CardFace f;
    f.triggers.append(ScriptAbility::parse(trigger));
    f.svars.insert("TrigUntap", untap);
    return f;
}

TEST(UntapControlledByTriggeredPlayer, SupportedBehindAMatchingTrigger)
{
    CardFace f =
        faceWith("Mode$ Phase | Phase$ Draw | ValidPlayer$ Player | TriggerZones$ Battlefield | Execute$ TrigUntap",
                 "DB$ Untap | Defined$ TriggeredPlayer | UntapType$ Land.ControlledBy TriggeredPlayer | "
                 "UntapUpTo$ True | Amount$ 1");
    const auto r = checkSupport(f).abilities[0];
    EXPECT_TRUE(r.supported) << qPrintable(r.reasons.join(","));
}

TEST(UntapControlledByTriggeredPlayer, StaysManualWithoutATrigger)
{
    CardFace f;
    f.abilities.append(ScriptAbility::parse("SP$ Untap | Defined$ TriggeredPlayer | "
                                            "UntapType$ Land.ControlledBy TriggeredPlayer | UntapUpTo$ True | "
                                            "Amount$ 1"));
    const auto r = checkSupport(f).abilities[0];
    EXPECT_FALSE(r.supported);
    EXPECT_TRUE(r.reasons.contains("defined:Untap.TriggeredPlayer"));
}
