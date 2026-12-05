#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/trigger_spec.h>

using namespace rules;

namespace
{

TriggerSpec specOf(const QString &params)
{
    return TriggerSpec::parse(ScriptAbility::parse(params));
}

CardFacts creature(bool youControl, bool isSource)
{
    CardFacts facts;
    facts.typesKnown = true;
    facts.types = {QStringLiteral("Creature"), QStringLiteral("Elf")};
    facts.youControl = youControl;
    facts.isSource = isSource;
    return facts;
}

} // namespace

TEST(TriggerSpec, WatcherEntersAndDiesSelectorsAreSupported)
{
    const TriggerSpec enters = specOf("Mode$ ChangesZone | Destination$ Battlefield | "
                                      "ValidCard$ Creature.Other+YouCtrl | TriggerZones$ Battlefield | Execute$ X");
    EXPECT_TRUE(enters.matches(TriggerSpec::Event::Entered));
    EXPECT_FALSE(enters.selfOnly);
    EXPECT_EQ(enters.validCard.matches(creature(true, false)), Match::Yes);
    EXPECT_EQ(enters.validCard.matches(creature(true, true)), Match::No) << "Other excludes the watcher itself";
    EXPECT_EQ(enters.validCard.matches(creature(false, false)), Match::No) << "YouCtrl excludes an opponent's";

    const TriggerSpec dies = specOf("Mode$ ChangesZone | Origin$ Battlefield | Destination$ Graveyard | "
                                    "ValidCard$ Creature.OppCtrl | TriggerZones$ Battlefield | Execute$ X");
    EXPECT_TRUE(dies.matches(TriggerSpec::Event::Dies));
    EXPECT_FALSE(dies.matches(TriggerSpec::Event::Entered));
    EXPECT_EQ(dies.validCard.matches(creature(false, false)), Match::Yes);
}

TEST(TriggerSpec, SelfTriggerStillSaysSelfOnly)
{
    const TriggerSpec self = specOf("Mode$ ChangesZone | Destination$ Battlefield | ValidCard$ Card.Self | Execute$ X");
    EXPECT_TRUE(self.selfOnly);
    EXPECT_EQ(self.validCard.matches(creature(true, true)), Match::Yes);
    EXPECT_EQ(self.validCard.matches(creature(true, false)), Match::No);
}

TEST(TriggerSpec, WatcherShapesTheServerCannotJudgeNameTheirReason)
{
    EXPECT_EQ(specOf("Mode$ ChangesZone | Destination$ Battlefield | ValidCard$ Creature.cmcLE3 | Execute$ X")
                  .unsupported,
              QStringList{"trigger-valid:Creature.cmcLE3"});
    EXPECT_EQ(specOf("Mode$ ChangesZone | Destination$ Battlefield | ValidCard$ Creature.EnchantedBy | Execute$ X")
                  .unsupported,
              QStringList{"trigger-valid:Creature.EnchantedBy"});
    EXPECT_EQ(specOf("Mode$ ChangesZone | Destination$ Battlefield | Execute$ X").unsupported,
              QStringList{"trigger-valid:(none)"});
    EXPECT_EQ(specOf("Mode$ ChangesZone | Destination$ Battlefield | ValidCard$ Creature | "
                     "TriggerZones$ Graveyard | Execute$ X")
                  .unsupported,
              QStringList{"trigger-zone:TriggerZones.Graveyard"});
}

TEST(TriggerSpec, UnknownTypesAreNotAYes)
{
    const TriggerSpec spec = specOf("Mode$ ChangesZone | Destination$ Battlefield | ValidCard$ Artifact | Execute$ X");
    CardFacts token; // an unscripted token: no known types
    EXPECT_EQ(spec.validCard.matches(token), Match::Unknown);
}
