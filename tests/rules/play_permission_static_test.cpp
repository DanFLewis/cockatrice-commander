// Static lines below are made-up values in Forge syntax; no card scripts are copied.

#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/play_permission_static.h>

using namespace rules;

namespace
{
PlayPermissionStatic permission(const char *line)
{
    return PlayPermissionStatic::parse(ScriptAbility::parse(QString::fromLatin1(line)));
}
} // namespace

TEST(PlayPermissionStatic, SecondaryOnlyHidesTheDescription)
{
    const PlayPermissionStatic p = permission("Mode$ Continuous | Affected$ Land.TopLibrary+YouCtrl | "
                                              "AffectedZone$ Library | MayPlay$ True | Secondary$ True");
    EXPECT_TRUE(p.isSupported()) << p.reasons.join(',').toStdString();
    EXPECT_TRUE(p.topOnly);
}

TEST(PlayPermissionStatic, DontGrantZonePermissionsIsAPriceOnlyLine)
{
    const PlayPermissionStatic p =
        permission("Mode$ Continuous | Affected$ Card.nonLand+cmcLE3 | AffectedZone$ Hand,Graveyard,Library,Exile | "
                   "MayPlay$ True | MayPlayWithoutManaCost$ True | MayPlayDontGrantZonePermissions$ True");
    EXPECT_TRUE(p.present);
    EXPECT_TRUE(p.costOnly);
    EXPECT_TRUE(p.reasons.isEmpty()) << p.reasons.join(',').toStdString();
    EXPECT_FALSE(p.isSupported()); // nothing for the server to list

    const PlayPermissionStatic single = permission("Mode$ Continuous | Affected$ Card.YouOwn | AffectedZone$ Hand | "
                                                   "MayPlay$ True | MayPlayDontGrantZonePermissions$ True");
    EXPECT_TRUE(single.reasons.isEmpty()) << single.reasons.join(',').toStdString();

    // Without the word a Hand permission is still refused, and a False value is not read.
    EXPECT_TRUE(permission("Mode$ Continuous | Affected$ Card.YouOwn | AffectedZone$ Hand | MayPlay$ True")
                    .reasons.contains(QStringLiteral("mayplay:zone.Hand")));
    EXPECT_FALSE(permission("Mode$ Continuous | Affected$ Card.YouOwn | AffectedZone$ Hand | MayPlay$ True | "
                            "MayPlayDontGrantZonePermissions$ False")
                     .reasons.isEmpty());
}

TEST(PlayPermissionStatic, SecondaryDoesNotHideALimit)
{
    // LIVE-LIMIT: a card's own static naming every matching card in the zone (Muldrotha, Karador), not just a
    // remembered/exiled set, is supported too.
    const PlayPermissionStatic p = permission("Mode$ Continuous | Affected$ Land.YouOwn | AffectedZone$ Graveyard | "
                                              "MayPlay$ True | MayPlayLimit$ 1 | Secondary$ True");
    EXPECT_TRUE(p.isSupported()) << p.reasons.join(',').toStdString();
    EXPECT_EQ(p.limit, 1);
}

TEST(PlayPermissionStatic, OnlyExactlyOneLimitIsSupported)
{
    const PlayPermissionStatic p = permission(
        "Mode$ Continuous | Affected$ Land.YouOwn | AffectedZone$ Graveyard | MayPlay$ True | MayPlayLimit$ 2");
    EXPECT_FALSE(p.isSupported());
    EXPECT_EQ(p.reasons, QStringList{QStringLiteral("mayplay:limit")});
}

TEST(PlayPermissionStatic, OneCastAmongRememberedCardsIsReadAndExileStackIsExile)
{
    const PlayPermissionStatic p = permission("Mode$ Continuous | AffectedZone$ Exile,Stack | MayPlay$ True | "
                                              "Affected$ Instant.IsRemembered,Sorcery.IsRemembered | MayPlayLimit$ 1");
    EXPECT_TRUE(p.isSupported()) << p.reasons.join(',').toStdString();
    EXPECT_EQ(p.limit, 1);
    EXPECT_EQ(p.zone, QStringLiteral("Exile"));
}

TEST(PlayPermissionStatic, OneCastAmongCardsExiledWithSourceIsRead)
{
    const PlayPermissionStatic p = permission("Mode$ Continuous | AffectedZone$ Exile | MayPlay$ True | "
                                              "Affected$ Card.nonLand+cmcLEX+ExiledWithSource+ThisTurnEntered | "
                                              "MayPlayLimit$ 1 | MayPlayWithoutManaCost$ True");
    EXPECT_TRUE(p.isSupported()) << p.reasons.join(',').toStdString();
    EXPECT_EQ(p.limit, 1);
    EXPECT_TRUE(p.affected.usesX());
}

TEST(PlayPermissionStatic, MixingRememberedAndExiledWithSourceAlternativesIsRead)
{
    const PlayPermissionStatic p = permission("Mode$ Continuous | AffectedZone$ Exile | MayPlay$ True | "
                                              "Affected$ Instant.IsRemembered,Sorcery.ExiledWithSource | "
                                              "MayPlayLimit$ 1");
    EXPECT_TRUE(p.isSupported()) << p.reasons.join(',').toStdString();
    EXPECT_EQ(p.limit, 1);
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
