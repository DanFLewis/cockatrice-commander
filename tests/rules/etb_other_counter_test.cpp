// ETBReplacement:Other counter lines (Metallic Mimic) and the keyword check that recognises them.

#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/etb_counter.h>
#include <libcockatrice/rules/script_support.h>

using namespace rules;

TEST(EtbOtherCounter, ParsesMimicLine)
{
    QMap<QString, QString> svars;
    svars["AddExtraCounter"] = "DB$ PutCounter | ETB$ True | Defined$ ReplacedCard | CounterType$ P1P1 | CounterNum$ 1";
    const EtbOtherCounter c = EtbOtherCounter::parse(
        "ETBReplacement:Other:AddExtraCounter:Mandatory:Battlefield:Creature.ChosenType+Other+YouCtrl", svars);
    EXPECT_TRUE(c.isValid());
    EXPECT_EQ(c.type, QStringLiteral("P1P1"));
    EXPECT_EQ(c.count, 1);
    EXPECT_EQ(c.selector, QStringLiteral("Creature.ChosenType+Other+YouCtrl"));
}

TEST(EtbOtherCounter, ChooseLineIsNotCounterLine)
{
    QMap<QString, QString> svars;
    svars["ChooseCT"] = "DB$ ChooseType | Type$ Creature";
    EXPECT_FALSE(EtbOtherCounter::parse("ETBReplacement:Other:ChooseCT", svars).present);
}

TEST(EtbOtherCounter, OptionalVariantStaysManual)
{
    QMap<QString, QString> svars;
    svars["A"] = "DB$ PutCounter | ETB$ True | Defined$ ReplacedCard | CounterType$ P1P1 | CounterNum$ 1";
    EXPECT_FALSE(EtbOtherCounter::parse("ETBReplacement:Other:A:Optional:Battlefield:Creature.YouCtrl", svars).isValid());
}
