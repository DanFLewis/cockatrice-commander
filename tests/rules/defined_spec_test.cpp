#include <gtest/gtest.h>
#include <libcockatrice/rules/defined_spec.h>

using rules::DefinedSpec;

TEST(DefinedSpecTest, ReadsTheCommonForms)
{
    EXPECT_EQ(DefinedSpec::parse("Self").kind, DefinedSpec::Self);
    EXPECT_EQ(DefinedSpec::parse("Targeted").kind, DefinedSpec::Targeted);
    EXPECT_EQ(DefinedSpec::parse("ParentTarget").kind, DefinedSpec::Targeted);
    EXPECT_EQ(DefinedSpec::parse("Enchanted").kind, DefinedSpec::Enchanted);
    EXPECT_EQ(DefinedSpec::parse("Equipped").kind, DefinedSpec::Equipped);
    EXPECT_EQ(DefinedSpec::parse("Remembered").kind, DefinedSpec::Remembered);
    const DefinedSpec valid = DefinedSpec::parse("Valid Creature.YouCtrl");
    EXPECT_EQ(valid.kind, DefinedSpec::ValidCards);
    EXPECT_TRUE(valid.isSupported());
}

TEST(DefinedSpecTest, UnreadableFormsNameThemselves)
{
    for (const char *form : {"TriggeredCard", "You", "ChosenCard", "Imprinted", "Valid A & Valid B"}) {
        const DefinedSpec spec = DefinedSpec::parse(form);
        EXPECT_FALSE(spec.isSupported()) << form;
        EXPECT_EQ(spec.reasons("Pump", true), QStringList{QStringLiteral("defined:Pump.") + form}) << form;
    }
    EXPECT_EQ(DefinedSpec::parse("Valid Creature").reasons("ChangeZone", false),
              QStringList{QStringLiteral("defined:ChangeZone.Valid Creature")});
}
