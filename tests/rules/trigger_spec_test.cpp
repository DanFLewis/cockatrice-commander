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
    EXPECT_EQ(specOf("Mode$ ChangesZone | Destination$ Battlefield | ValidCard$ Creature.Green | Execute$ X")
                  .unsupported,
              QStringList{"trigger-valid:Creature.Green"});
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

namespace
{
TriggerSpec phaseSpec(const QString &extra)
{
    return specOf(QStringLiteral("Mode$ Phase | ") + extra + QStringLiteral(" | Execute$ X"));
}
} // namespace

TEST(TriggerSpecPhase, StaysManualWithTheSameReason)
{
    for (const QString &p : {"Phase$ Upkeep | ValidPlayer$ You", "Phase$ Upkeep | ValidPlayer$ Player",
                             "Phase$ End of Turn | ValidPlayer$ Opponent", "Phase$ Untap", "Phase$ Cleanup",
                             "Phase$ Upkeep | IsPresent$ Creature"}) {
        const TriggerSpec s = phaseSpec(p);
        EXPECT_FALSE(s.supported()) << p.toStdString();
        EXPECT_FALSE(s.matches(TriggerSpec::Event::Phase)) << p.toStdString();
        ASSERT_FALSE(s.unsupported.isEmpty());
        EXPECT_EQ(s.unsupported.first(), QStringLiteral("trigger:Phase")) << p.toStdString();
    }
}

TEST(TriggerSpecPhase, YourUpkeepAndPlayerFilters)
{
    const TriggerSpec you = phaseSpec("Phase$ Upkeep | ValidPlayer$ You | TriggerZones$ Battlefield");
    EXPECT_TRUE(you.phaseReady);
    EXPECT_EQ(you.event, TriggerSpec::Event::Phase);
    EXPECT_EQ(you.phase, 1);
    EXPECT_EQ(you.player, TriggerSpec::PlayerFilter::You);
    EXPECT_EQ(you.unsupported, QStringList{"trigger:Phase"});
    EXPECT_EQ(phaseSpec("Phase$ Upkeep | ValidPlayer$ Player").player, TriggerSpec::PlayerFilter::Any);
    EXPECT_EQ(phaseSpec("Phase$ Upkeep").player, TriggerSpec::PlayerFilter::Any);
    const TriggerSpec opp = phaseSpec("Phase$ End of Turn | ValidPlayer$ Opponent");
    EXPECT_TRUE(opp.phaseReady);
    EXPECT_EQ(opp.phase, 10);
    EXPECT_EQ(opp.player, TriggerSpec::PlayerFilter::Opponent);
}

TEST(TriggerSpecPhase, PhaseNamesMapToNumbers)
{
    const QList<QPair<QString, int>> table = {{"Upkeep", 1},      {"Draw", 2},      {"Main1", 3},
                                              {"BeginCombat", 4}, {"EndCombat", 8}, {"Main2", 9},
                                              {"End of Turn", 10}};
    for (const auto &[name, number] : table) {
        const TriggerSpec s = phaseSpec("Phase$ " + name);
        EXPECT_EQ(s.phase, number) << name.toStdString();
        EXPECT_TRUE(s.phaseReady) << name.toStdString();
    }
}

TEST(TriggerSpecPhase, UntapAndCleanupAreNotReady)
{
    for (const QString &name : {"Untap", "Cleanup"}) {
        const TriggerSpec s = phaseSpec("Phase$ " + name);
        EXPECT_EQ(s.phase, -1);
        EXPECT_FALSE(s.phaseReady);
        EXPECT_TRUE(s.unsupported.contains("trigger-param:Phase.Phase"));
    }
}

TEST(TriggerSpecPhase, OtherParametersAreNotReady)
{
    const TriggerSpec present = phaseSpec("Phase$ Upkeep | IsPresent$ Creature.YouCtrl");
    EXPECT_FALSE(present.phaseReady);
    EXPECT_TRUE(present.unsupported.contains("trigger-param:Phase.IsPresent"));
    EXPECT_FALSE(phaseSpec("Phase$ Upkeep | PlayerTurn$ True").phaseReady);
    EXPECT_FALSE(phaseSpec("Phase$ Upkeep | OpponentTurn$ True").phaseReady);
    EXPECT_FALSE(phaseSpec("Phase$ Upkeep | TriggerZones$ Graveyard").phaseReady);
    EXPECT_FALSE(phaseSpec("Phase$ Upkeep | Bogus$ 1").phaseReady);
    EXPECT_FALSE(phaseSpec("Phase$ Upkeep | ValidPlayer$ Player.Other").phaseReady);
}

TEST(TriggerSpecPhase, ChangesZoneAndOtherModesUnchanged)
{
    const TriggerSpec etb = specOf("Mode$ ChangesZone | Destination$ Battlefield | ValidCard$ Card.Self | Execute$ X");
    EXPECT_TRUE(etb.supported());
    EXPECT_FALSE(etb.phaseReady);
    EXPECT_EQ(etb.phase, -1);
    EXPECT_EQ(specOf("Mode$ Attacks | ValidCard$ Card.Self").unsupported, QStringList{"trigger:Attacks"});
}
