// Manifest DefinedPlayer$ You / TargetedController (the controller of an earlier link's target).

#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/script_support.h>

using namespace rules;

TEST(ManifestDefinedPlayer, TargetedControllerAfterTargetedLink)
{
    CardFace face;
    face.abilities.append(ScriptAbility::parse("SP$ ChangeZone | Origin$ Battlefield | Destination$ Exile | "
                                               "ValidTgts$ Creature | SubAbility$ DBManifest"));
    face.svars.insert("DBManifest", "DB$ Manifest | DefinedPlayer$ TargetedController");
    EXPECT_TRUE(checkSupport(face).abilities[0].supported);
}

TEST(ManifestDefinedPlayer, TargetedControllerNeedsATarget)
{
    CardFace face;
    face.abilities.append(ScriptAbility::parse("SP$ Manifest | DefinedPlayer$ TargetedController"));
    EXPECT_FALSE(checkSupport(face).abilities[0].supported);
}

TEST(ManifestDefinedPlayer, YouAllowedOtherFormsManual)
{
    CardFace you;
    you.abilities.append(ScriptAbility::parse("SP$ Manifest | DefinedPlayer$ You"));
    EXPECT_TRUE(checkSupport(you).abilities[0].supported);

    CardFace other;
    other.abilities.append(ScriptAbility::parse("SP$ Manifest | DefinedPlayer$ Opponent"));
    EXPECT_FALSE(checkSupport(other).abilities[0].supported);
}
