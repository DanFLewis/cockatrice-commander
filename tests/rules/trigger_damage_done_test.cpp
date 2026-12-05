#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/trigger_mode.h>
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

TEST(TriggerDamageDone, RegisteredForBothModesAndParsedOnly)
{
    const TriggerMode *mode = TriggerModeRegistry::instance().find("DamageDone");
    ASSERT_NE(mode, nullptr);
    EXPECT_EQ(TriggerModeRegistry::instance().find("DamageDoneOnce"), mode);
    EXPECT_TRUE(mode->events.isEmpty()) << "the server half arrives with TRIG-S7b";
}

TEST(TriggerDamageDone, SelfDealsCombatDamageToAPlayer)
{
    const TriggerSpec spec = specOf("Mode$ DamageDone | ValidSource$ Card.Self | ValidTarget$ Player | "
                                    "CombatDamage$ True | Execute$ TrigDraw | TriggerDescription$ x");
    EXPECT_FALSE(spec.supported());
    EXPECT_EQ(spec.unsupported, QStringList{"trigger:DamageDone"}) << "only the gate keeps it manual";
    const DamageDoneSpec &dd = spec.damageDone;
    EXPECT_FALSE(dd.once);
    EXPECT_TRUE(dd.source.selfOnly);
    EXPECT_EQ(dd.source.card.matches(creature(true, true)), Match::Yes);
    EXPECT_EQ(dd.source.card.matches(creature(true, false)), Match::No);
    EXPECT_TRUE(dd.target.anyPlayer);
    EXPECT_FALSE(dd.target.cards);
    EXPECT_TRUE(dd.target.acceptsPlayer(true));
    EXPECT_TRUE(dd.target.acceptsPlayer(false));
    EXPECT_EQ(dd.combat, DamageDoneSpec::Combat::Only);
    EXPECT_EQ(dd.execute, QStringLiteral("TrigDraw"));
    EXPECT_EQ(spec.execute, QStringLiteral("TrigDraw"));
}

TEST(TriggerDamageDone, OpponentAndYouTargets)
{
    const DamageDoneSpec opp =
        specOf("Mode$ DamageDone | ValidSource$ Creature.YouCtrl | ValidTarget$ Opponent | Execute$ X").damageDone;
    EXPECT_TRUE(opp.target.acceptsPlayer(false));
    EXPECT_FALSE(opp.target.acceptsPlayer(true));
    EXPECT_EQ(opp.source.card.matches(creature(true, false)), Match::Yes);
    EXPECT_EQ(opp.source.card.matches(creature(false, false)), Match::No);
    EXPECT_EQ(opp.combat, DamageDoneSpec::Combat::Any);

    const DamageDoneSpec alt =
        specOf("Mode$ DamageDone | ValidSource$ Creature | ValidTarget$ Player.Opponent | Execute$ X").damageDone;
    EXPECT_TRUE(alt.target.opponent);

    const DamageDoneSpec you = specOf("Mode$ DamageDone | ValidTarget$ You | Execute$ X").damageDone;
    EXPECT_TRUE(you.target.acceptsPlayer(true));
    EXPECT_FALSE(you.target.acceptsPlayer(false));
    EXPECT_TRUE(you.source.any) << "no ValidSource$: any source";
}

TEST(TriggerDamageDone, PlayerAndCardTargetAlternatives)
{
    const TriggerSpec spec =
        specOf("Mode$ DamageDone | ValidSource$ Card.Self | ValidTarget$ Player,Planeswalker | Execute$ X");
    EXPECT_EQ(spec.unsupported, QStringList{"trigger:DamageDone"});
    EXPECT_TRUE(spec.damageDone.target.anyPlayer);
    EXPECT_TRUE(spec.damageDone.target.cards);
    EXPECT_FALSE(spec.damageDone.target.selfOnly);

    const DamageDoneSpec selfTarget =
        specOf("Mode$ DamageDone | ValidSource$ Creature | ValidTarget$ Card.Self | Execute$ X").damageDone;
    EXPECT_TRUE(selfTarget.target.selfOnly);
    EXPECT_FALSE(selfTarget.target.acceptsPlayer(true));
}

TEST(TriggerDamageDone, NonCombatAndOptionalAndZones)
{
    const TriggerSpec spec = specOf("Mode$ DamageDone | ValidSource$ Card.Self | ValidTarget$ Creature | "
                                    "CombatDamage$ False | OptionalDecider$ You | TriggerZones$ Battlefield | Execute$ X");
    EXPECT_EQ(spec.unsupported, QStringList{"trigger:DamageDone"});
    EXPECT_EQ(spec.damageDone.combat, DamageDoneSpec::Combat::NonCombat);
    EXPECT_TRUE(spec.damageDone.optional);
    EXPECT_TRUE(spec.optional);

    EXPECT_EQ(specOf("Mode$ DamageDone | ValidTarget$ Player | TriggerZones$ Graveyard | Execute$ X").unsupported,
              (QStringList{"trigger:DamageDone", "trigger-zone:TriggerZones.Graveyard"}));
}

TEST(TriggerDamageDone, OnceVariantIsMarkedAndKeepsItsOwnGate)
{
    const TriggerSpec spec = specOf("Mode$ DamageDoneOnce | ValidSource$ Creature.YouCtrl | ValidTarget$ Player | "
                                    "CombatDamage$ True | Execute$ X");
    EXPECT_TRUE(spec.damageDone.once);
    EXPECT_EQ(spec.mode, QStringLiteral("DamageDoneOnce"));
    EXPECT_EQ(spec.unsupported, QStringList{"trigger:DamageDoneOnce"});
}

TEST(TriggerDamageDone, ShapesTheServerCannotJudgeNameTheirReason)
{
    EXPECT_EQ(specOf("Mode$ DamageDone | ValidSource$ Creature.EquippedBy | ValidTarget$ Player | Execute$ X")
                  .unsupported,
              (QStringList{"trigger:DamageDone", "trigger-valid:Creature.EquippedBy"}));
    EXPECT_EQ(specOf("Mode$ DamageDone | ValidSource$ Card.YouCtrl,Emblem.YouCtrl | ValidTarget$ Player | Execute$ X")
                  .unsupported,
              (QStringList{"trigger:DamageDone", "trigger-valid:Card.YouCtrl,Emblem.YouCtrl"}));
    EXPECT_EQ(specOf("Mode$ DamageDone | ValidSource$ Card.Self | ValidTarget$ Player.TriggeredDefendingPlayer | "
                     "Execute$ X")
                  .unsupported,
              (QStringList{"trigger:DamageDone", "trigger-valid:Player.TriggeredDefendingPlayer"}));
    EXPECT_EQ(specOf("Mode$ DamageDone | ValidSource$ Card.Self | ValidTarget$ Player | DamageAmount$ GE3 | "
                     "Execute$ X")
                  .unsupported,
              (QStringList{"trigger:DamageDone", "trigger-param:DamageDone.DamageAmount"}));
    EXPECT_EQ(specOf("Mode$ DamageDoneOnce | ValidTarget$ Player | IsPresent$ Creature | Execute$ X").unsupported,
              (QStringList{"trigger:DamageDoneOnce", "trigger-param:DamageDoneOnce.IsPresent"}));
    EXPECT_EQ(specOf("Mode$ DamageDone | ValidTarget$ Player | CombatDamage$ Maybe | Execute$ X").unsupported,
              (QStringList{"trigger:DamageDone", "trigger-param:DamageDone.CombatDamage"}));
    EXPECT_EQ(specOf("Mode$ DamageDone | ValidTarget$ Player | OptionalDecider$ Opponent | Execute$ X").unsupported,
              (QStringList{"trigger:DamageDone", "trigger-param:DamageDone.OptionalDecider"}));
}

TEST(TriggerDamageDone, EveryParsedShapeStaysManual)
{
    for (const char *line :
         {"Mode$ DamageDone | ValidSource$ Card.Self | ValidTarget$ Player | CombatDamage$ True | Execute$ X",
          "Mode$ DamageDoneOnce | ValidSource$ Creature.YouCtrl | ValidTarget$ Opponent | Execute$ X",
          "Mode$ DamageDone | ValidTarget$ You | Execute$ X"}) {
        const TriggerSpec spec = specOf(QString::fromLatin1(line));
        EXPECT_FALSE(spec.supported()) << line;
        EXPECT_FALSE(spec.matches(TriggerSpec::Event::Entered)) << line;
        EXPECT_EQ(spec.event, TriggerSpec::Event::None) << line;
    }
}
