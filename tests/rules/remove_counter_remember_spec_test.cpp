// RemoveCounter | RememberRemoved$ True: the removed count is remembered for the later links.

#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/script_support.h>

using namespace rules;

TEST(RemoveCounterRemember, FixedAndAllFormsAreSupported)
{
    for (const char *line : {"DB$ RemoveCounter | Defined$ Self | CounterType$ P1P1 | CounterNum$ 1 | RememberRemoved$ True",
                             "DB$ RemoveCounter | CounterType$ CHARGE | CounterNum$ All | RememberRemoved$ True",
                             "SP$ RemoveCounter | ValidTgts$ Creature.YouCtrl | CounterType$ P1P1 | CounterNum$ All | "
                             "RememberRemoved$ True"}) {
        EXPECT_EQ(checkAbilityLink(ScriptAbility::parse(line)), QStringList{}) << line;
    }
}

TEST(RemoveCounterRemember, OtherFormsStayManual)
{
    EXPECT_TRUE(checkAbilityLink(ScriptAbility::parse("DB$ RemoveCounter | Defined$ Self | CounterType$ P1P1 | "
                                                      "CounterNum$ 1 | RememberRemoved$ Foo"))
                    .contains(QStringLiteral("param:RemoveCounter.RememberRemoved")));
    EXPECT_TRUE(checkAbilityLink(ScriptAbility::parse("DB$ RemoveCounter | Defined$ Self | CounterType$ P1P1 | "
                                                      "CounterNum$ 1 | Optional$ True | RememberRemoved$ True"))
                    .contains(QStringLiteral("param:RemoveCounter.RememberRemoved-with-Optional")));
}
