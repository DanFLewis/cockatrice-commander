// ChangeZoneAll Defined$ You / Opponent / Player: the support check. Scripts are made-up cards.

#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/script_support.h>

using namespace rules;

namespace
{
bool supported(const QString &defined)
{
    const QString text = "Name:Test Defined\nManaCost:2 U\nTypes:Sorcery\nA:SP$ ChangeZoneAll | Defined$ " + defined +
                         " | ChangeType$ Card | Origin$ Graveyard | Destination$ Exile\n";
    const FaceSupport s = checkSupport(CardScript::parse(text).faces[0]);
    return s.abilities.size() == 1 && s.abilities[0].supported;
}
} // namespace

TEST(ZoneAllDefined, PlayerFormsAreSupported)
{
    EXPECT_TRUE(supported("You"));
    EXPECT_TRUE(supported("Opponent"));
    EXPECT_TRUE(supported("Player"));
}

TEST(ZoneAllDefined, OtherFormsStayManual)
{
    EXPECT_FALSE(supported("Targeted"));
    EXPECT_FALSE(supported("TargetedController"));
    EXPECT_FALSE(supported("TriggeredPlayer"));
    EXPECT_FALSE(supported("Player.IsRemembered"));
}
