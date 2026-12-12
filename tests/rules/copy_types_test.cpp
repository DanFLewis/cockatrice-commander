// CopyPermanent SetCreatureTypes$ / RemoveCardTypes$ / RemoveSubTypes$ and comma-separated SetColor$ (CR 707.9b).

#include <gtest/gtest.h>
#include <libcockatrice/rules/copy_spec.h>
#include <libcockatrice/rules/script_support.h>

using namespace rules;

namespace
{
CopySpec parseLine(const QString &abilityText)
{
    CopySpec spec;
    EXPECT_TRUE(CopySpec::parse(ScriptAbility::parse(abilityText), {}, spec)) << abilityText.toStdString();
    return spec;
}

bool supported(const QString &line)
{
    return checkAbilityLink(ScriptAbility::parse(line), false, nullptr).isEmpty();
}
} // namespace

TEST(CopyTypes, SetCreatureTypesIsRead)
{
    const CopySpec s = parseLine("DB$ CopyPermanent | Defined$ Remembered | SetPower$ 4 | SetToughness$ 4 | "
                                 "SetColor$ Black | SetCreatureTypes$ Zombie");
    EXPECT_TRUE(s.isSupported());
    EXPECT_TRUE(s.setsCreatureTypes);
    EXPECT_EQ(s.setCreatureTypes, QStringList{"Zombie"});
}

TEST(CopyTypes, RemoveFlagsAreRead)
{
    const CopySpec s = parseLine("AB$ CopyPermanent | Defined$ Targeted | AddTypes$ Creature & Dinosaur | "
                                 "RemoveCardTypes$ True | RemoveSubTypes$ True | ValidTgts$ Creature");
    EXPECT_TRUE(s.isSupported());
    EXPECT_TRUE(s.removeCardTypes);
    EXPECT_TRUE(s.removeSubTypes);
    EXPECT_EQ(s.addTypes, (QStringList{"Creature", "Dinosaur"}));
}

TEST(CopyTypes, CommaSeparatedColours)
{
    const CopySpec s = parseLine("AB$ CopyPermanent | ValidTgts$ Creature | SetColor$ Black,Green");
    EXPECT_TRUE(s.isSupported());
    EXPECT_EQ(s.setColors, (QStringList{"Black", "Green"}));
}

TEST(CopyTypes, ComputedValuesStayManual)
{
    EXPECT_FALSE(parseLine("SP$ CopyPermanent | ValidTgts$ Creature | SetCreatureTypes$ ChosenType").isSupported());
    EXPECT_FALSE(parseLine("SP$ CopyPermanent | ValidTgts$ Creature | RemoveCardTypes$ Maybe").isSupported());
    EXPECT_FALSE(parseLine("DB$ Clone | Choices$ Creature | SetCreatureTypes$ Zombie").isSupported());
}

TEST(CopyTypes, SupportCheckAccepts)
{
    EXPECT_TRUE(supported("SP$ CopyPermanent | ValidTgts$ Creature | SetCreatureTypes$ Frog | SetColor$ Green"));
    EXPECT_TRUE(supported("SP$ CopyPermanent | ValidTgts$ Creature | AddTypes$ Artifact | RemoveCardTypes$ True"));
}
