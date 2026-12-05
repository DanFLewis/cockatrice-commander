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
    facts.types = {QStringLiteral("Creature")};
    facts.youControl = youControl;
    facts.isSource = isSource;
    return facts;
}

} // namespace

TEST(TriggerAttacks, SelfAttackTriggerParsesButStaysGated)
{
    const TriggerSpec spec = specOf("Mode$ Attacks | ValidCard$ Card.Self | OptionalDecider$ You | Execute$ TrigX | "
                                    "TriggerDescription$ Whenever this attacks, you may do a thing.");
    EXPECT_EQ(spec.event, TriggerSpec::Event::Attacks);
    EXPECT_TRUE(spec.selfOnly);
    EXPECT_TRUE(spec.attacks.selfOnly);
    EXPECT_TRUE(spec.attacks.optional);
    EXPECT_FALSE(spec.attacks.declaredBatch);
    EXPECT_EQ(spec.attacks.execute, QStringLiteral("TrigX"));
    EXPECT_EQ(spec.unsupported, QStringList{"trigger:Attacks"}) << "only the gate keeps it manual";
    EXPECT_FALSE(spec.matches(TriggerSpec::Event::Attacks));
    EXPECT_TRUE(spec.attacks.unsupported.isEmpty());
}

TEST(TriggerAttacks, WatcherSelectorIsJudgedAgainstTheAttacker)
{
    const TriggerSpec spec =
        specOf("Mode$ Attacks | ValidCard$ Creature.YouCtrl | TriggerZones$ Battlefield | Execute$ TrigX");
    EXPECT_FALSE(spec.selfOnly);
    EXPECT_TRUE(spec.attacks.unsupported.isEmpty());
    EXPECT_EQ(spec.attacks.attackers.matches(creature(true, false)), Match::Yes);
    EXPECT_EQ(spec.attacks.attackers.matches(creature(false, false)), Match::No);
    EXPECT_EQ(specOf("Mode$ Attacks | ValidCard$ Creature.Self | Execute$ X").attacks.attackers.matches(creature(true, true)),
              Match::Yes);
}

TEST(TriggerAttacks, AttackedAndAloneAreParsed)
{
    const TriggerSpec spec = specOf("Mode$ Attacks | ValidCard$ Card.Self | Attacked$ You,Planeswalker.YouCtrl | "
                                    "Alone$ True | Execute$ X");
    EXPECT_TRUE(spec.attacks.unsupported.isEmpty());
    EXPECT_TRUE(spec.attacks.alone);
    using Kind = AttackTargets::Kind;
    EXPECT_TRUE(spec.attacks.attacked.accepts(Kind::Player, true));
    EXPECT_FALSE(spec.attacks.attacked.accepts(Kind::Player, false));
    EXPECT_TRUE(spec.attacks.attacked.accepts(Kind::Planeswalker, true));
    EXPECT_FALSE(spec.attacks.attacked.accepts(Kind::Planeswalker, false));

    const TriggerSpec opp = specOf("Mode$ Attacks | ValidCard$ Card.Self | Attacked$ Player.Opponent | Execute$ X");
    EXPECT_TRUE(opp.attacks.unsupported.isEmpty());
    EXPECT_TRUE(opp.attacks.attacked.accepts(AttackTargets::Kind::Player, false));
    EXPECT_FALSE(opp.attacks.attacked.accepts(AttackTargets::Kind::Player, true));
    EXPECT_FALSE(opp.attacks.attacked.accepts(AttackTargets::Kind::Planeswalker, false));

    const TriggerSpec any = specOf("Mode$ Attacks | ValidCard$ Card.Self | Execute$ X");
    EXPECT_TRUE(any.attacks.attacked.accepts(AttackTargets::Kind::Planeswalker, false));
    EXPECT_FALSE(any.attacks.alone);

    const TriggerSpec anyPlayer = specOf("Mode$ Attacks | ValidCard$ Card.Self | Attacked$ Player | Execute$ X");
    EXPECT_TRUE(anyPlayer.attacks.attacked.accepts(AttackTargets::Kind::Player, true));
    EXPECT_FALSE(anyPlayer.attacks.attacked.accepts(AttackTargets::Kind::Planeswalker, true));
}

TEST(TriggerAttacks, AttackersDeclaredBatch)
{
    const TriggerSpec spec = specOf("Mode$ AttackersDeclared | AttackingPlayer$ You | ValidAttackers$ Creature.YouCtrl | "
                                    "AttackedTarget$ Opponent,Planeswalker.OppCtrl | Execute$ X");
    EXPECT_EQ(spec.event, TriggerSpec::Event::Attacks);
    EXPECT_TRUE(spec.attacks.declaredBatch);
    EXPECT_TRUE(spec.attacks.unsupported.isEmpty());
    EXPECT_EQ(spec.attacks.attackingPlayer, AttacksSpec::Who::You);
    EXPECT_EQ(spec.unsupported, QStringList{"trigger:AttackersDeclared"});
    EXPECT_TRUE(spec.attacks.attacked.accepts(AttackTargets::Kind::Player, false));
    EXPECT_TRUE(spec.attacks.attacked.accepts(AttackTargets::Kind::Planeswalker, false));
    EXPECT_FALSE(spec.attacks.attacked.accepts(AttackTargets::Kind::Planeswalker, true));

    const TriggerSpec bare = specOf("Mode$ AttackersDeclared | AttackingPlayer$ Player.Opponent | Execute$ X");
    EXPECT_TRUE(bare.attacks.unsupported.isEmpty()) << "no ValidAttackers means any attacker";
    EXPECT_EQ(bare.attacks.attackingPlayer, AttacksSpec::Who::Opponent);
    EXPECT_EQ(bare.attacks.attackers.matches(creature(false, false)), Match::Yes);
}

TEST(TriggerAttacks, UnsupportedShapesNameTheirReason)
{
    auto reasons = [](const QString &line) { return specOf(line).attacks.unsupported; };
    EXPECT_EQ(reasons("Mode$ Attacks | ValidCard$ Card.Self+IsSaddled | Execute$ X"),
              QStringList{"trigger-valid:Card.Self+IsSaddled"});
    EXPECT_EQ(reasons("Mode$ Attacks | ValidCard$ Card.EquippedBy | Execute$ X"),
              QStringList{"trigger-valid:Card.EquippedBy"});
    EXPECT_EQ(reasons("Mode$ Attacks | Execute$ X"), QStringList{"trigger-valid:(none)"});
    EXPECT_EQ(reasons("Mode$ Attacks | ValidCard$ Card.Self | Attacked$ Player.withMostLife | Execute$ X"),
              QStringList{"trigger-param:Attacks.Attacked"});
    EXPECT_EQ(reasons("Mode$ Attacks | ValidCard$ Card.Self | Attacked$ Battle | Execute$ X"),
              QStringList{"trigger-param:Attacks.Attacked"});
    EXPECT_EQ(reasons("Mode$ Attacks | ValidCard$ Card.Self | IsPresent$ Creature | Execute$ X"),
              QStringList{"trigger-param:Attacks.IsPresent"});
    EXPECT_EQ(reasons("Mode$ Attacks | ValidCard$ Card.Self | CheckSVar$ X | SVarCompare$ GE3 | Execute$ X"),
              (QStringList{"trigger-param:Attacks.CheckSVar", "trigger-param:Attacks.SVarCompare"}));
    EXPECT_EQ(reasons("Mode$ Attacks | ValidCard$ Card.Self | Alone$ False | Execute$ X"),
              QStringList{"trigger-param:Attacks.Alone"});
    EXPECT_EQ(reasons("Mode$ Attacks | ValidCard$ Card.Self | OptionalDecider$ TriggeredAttackingPlayer | Execute$ X"),
              QStringList{"trigger-param:Attacks.OptionalDecider"});
    EXPECT_EQ(reasons("Mode$ Attacks | ValidCard$ Card.Self | TriggerZones$ Command | Execute$ X"),
              QStringList{"trigger-zone:TriggerZones.Command"});
    EXPECT_EQ(reasons("Mode$ AttackersDeclared | ValidAttackers$ Creature | ValidAttackersAmount$ GE3 | Execute$ X"),
              QStringList{"trigger-param:AttackersDeclared.ValidAttackersAmount"});
    EXPECT_EQ(reasons("Mode$ AttackersDeclared | AttackingPlayer$ Player.EnchantedBy | Execute$ X"),
              QStringList{"trigger-param:AttackersDeclared.AttackingPlayer"});
    EXPECT_EQ(reasons("Mode$ AttackersDeclared | AttackedTarget$ Player.hasInitiative | Execute$ X"),
              QStringList{"trigger-param:AttackersDeclared.AttackedTarget"});
}

TEST(TriggerAttacks, OtherAttackModesStayUnsupported)
{
    EXPECT_EQ(specOf("Mode$ AttackersDeclaredOneTarget | Execute$ X").unsupported,
              QStringList{"trigger:AttackersDeclaredOneTarget"});
    EXPECT_EQ(specOf("Mode$ Attacks | ValidCard$ Card.Self | Execute$ X").event, TriggerSpec::Event::Attacks);
}
