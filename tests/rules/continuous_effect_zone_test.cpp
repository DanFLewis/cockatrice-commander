/** @file continuous_effect_zone_test.cpp
 *  @brief EffectZone$ Battlefield on a Mode$ Continuous static is the default zone; other zones stay manual.
 *  @ingroup Tests
 */

#include <QStringList>
#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/statics/static_checks.h>

using namespace rules;

namespace
{

QStringList reasonsFor(const QString &line)
{
    CardFace face;
    QStringList reasons;
    statics::checkContinuous(face, ScriptAbility::parse(line), reasons);
    return reasons;
}

} // namespace

TEST(ContinuousEffectZone, BattlefieldIsTheDefaultZone)
{
    const QStringList reasons =
        reasonsFor(QStringLiteral("Mode$ Continuous | Affected$ Creature.YouCtrl | AddPower$ 1 | AddToughness$ 1 | "
                                  "EffectZone$ Battlefield"));
    EXPECT_FALSE(reasons.contains(QStringLiteral("static-param:Continuous.EffectZone")))
        << reasons.join(',').toStdString();
}

TEST(ContinuousEffectZone, OtherZonesStayManual)
{
    const QStringList reasons =
        reasonsFor(QStringLiteral("Mode$ Continuous | Affected$ Creature.YouCtrl | AddPower$ 1 | AddToughness$ 1 | "
                                  "EffectZone$ Command"));
    EXPECT_TRUE(reasons.contains(QStringLiteral("static-param:Continuous.EffectZone")));
}

TEST(ContinuousEffectZone, GoadStaysManual)
{
    const QStringList reasons =
        reasonsFor(QStringLiteral("Mode$ Continuous | AffectedDefined$ Enchanted | Affected$ Creature | Goad$ True"));
    EXPECT_TRUE(reasons.contains(QStringLiteral("static-param:Continuous.Goad")));
}
