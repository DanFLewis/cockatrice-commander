#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/trigger_spec.h>
#include <libcockatrice/rules/trigger_spellcast.h>

using namespace rules;

namespace
{

TriggerSpec specOf(const QString &params)
{
    return TriggerSpec::parse(ScriptAbility::parse(params));
}

SpellFacts spell(const QStringList &types, const QStringList &colors, bool youControl = true, bool isSource = false)
{
    SpellFacts facts;
    facts.card.typesKnown = true;
    facts.card.types = types;
    facts.card.youControl = youControl;
    facts.card.isSource = isSource;
    facts.colorsKnown = true;
    facts.colors = colors;
    return facts;
}

const QString gate = QStringLiteral("trigger:SpellCast");

} // namespace

TEST(TriggerSpellCast, WatcherParsesButStaysGated)
{
    const TriggerSpec s = specOf("Mode$ SpellCast | ValidCard$ Instant,Sorcery | ValidActivatingPlayer$ You | "
                                 "TriggerZones$ Battlefield | Execute$ TrigGrow | TriggerDescription$ Whenever...");
    EXPECT_EQ(s.event, TriggerSpec::Event::SpellCast);
    EXPECT_EQ(s.activator, TriggerSpec::PlayerFilter::You);
    EXPECT_EQ(s.execute, QStringLiteral("TrigGrow"));
    EXPECT_FALSE(s.optional);
    EXPECT_EQ(s.unsupported, QStringList{gate}) << "only the gate keeps it manual";
    EXPECT_FALSE(s.supported());
    EXPECT_EQ(s.spellFilter.matches(spell({"Instant"}, {"Red"})), Match::Yes);
    EXPECT_EQ(s.spellFilter.matches(spell({"Sorcery"}, {})), Match::Yes);
    EXPECT_EQ(s.spellFilter.matches(spell({"Creature"}, {"Red"})), Match::No);
}

TEST(TriggerSpellCast, SelfTrigger)
{
    const TriggerSpec s = specOf("Mode$ SpellCast | ValidCard$ Card.Self | Execute$ TrigStorm");
    EXPECT_TRUE(s.selfOnly);
    EXPECT_EQ(s.activator, TriggerSpec::PlayerFilter::Any);
    EXPECT_EQ(s.unsupported, QStringList{gate});
    EXPECT_EQ(s.spellFilter.matches(spell({"Instant"}, {"Blue"}, true, true)), Match::Yes);
    EXPECT_EQ(s.spellFilter.matches(spell({"Instant"}, {"Blue"}, true, false)), Match::No);
}

TEST(TriggerSpellCast, ColourFilters)
{
    const TriggerSpec red = specOf("Mode$ SpellCast | ValidCard$ Card.Red+YouCtrl | Execute$ X");
    EXPECT_EQ(red.unsupported, QStringList{gate});
    EXPECT_EQ(red.spellFilter.matches(spell({"Creature"}, {"Red", "Green"})), Match::Yes);
    EXPECT_EQ(red.spellFilter.matches(spell({"Creature"}, {"Green"})), Match::No);
    EXPECT_EQ(red.spellFilter.matches(spell({"Creature"}, {"Red"}, false)), Match::No) << "YouCtrl still applies";

    SpellFacts unknown = spell({"Creature"}, {});
    unknown.colorsKnown = false;
    EXPECT_EQ(red.spellFilter.matches(unknown), Match::Unknown);

    const TriggerSpec colorless = specOf("Mode$ SpellCast | ValidCard$ Card.Colorless | Execute$ X");
    EXPECT_EQ(colorless.spellFilter.matches(spell({"Artifact"}, {})), Match::Yes);
    EXPECT_EQ(colorless.spellFilter.matches(spell({"Artifact"}, {"Blue"})), Match::No);

    const TriggerSpec multi = specOf("Mode$ SpellCast | ValidCard$ Card.MultiColor | Execute$ X");
    EXPECT_EQ(multi.spellFilter.matches(spell({"Creature"}, {"Red", "White"})), Match::Yes);
    EXPECT_EQ(multi.spellFilter.matches(spell({"Creature"}, {"Red"})), Match::No);

    const TriggerSpec nonBlack = specOf("Mode$ SpellCast | ValidCard$ Creature.nonBlack,Instant.Blue | Execute$ X");
    EXPECT_EQ(nonBlack.unsupported, QStringList{gate});
    EXPECT_EQ(nonBlack.spellFilter.matches(spell({"Creature"}, {"Black"})), Match::No);
    EXPECT_EQ(nonBlack.spellFilter.matches(spell({"Creature"}, {"Green"})), Match::Yes);
    EXPECT_EQ(nonBlack.spellFilter.matches(spell({"Instant"}, {"Blue"})), Match::Yes);
}

TEST(TriggerSpellCast, ActivatingPlayerAndOptional)
{
    const TriggerSpec opp = specOf("Mode$ SpellCast | ValidCard$ Card | ValidActivatingPlayer$ Opponent | "
                                   "OptionalDecider$ You | Execute$ X");
    EXPECT_EQ(opp.activator, TriggerSpec::PlayerFilter::Opponent);
    EXPECT_TRUE(opp.optional);
    EXPECT_EQ(opp.unsupported, QStringList{gate});
    EXPECT_EQ(specOf("Mode$ SpellCast | ValidCard$ Card | ValidActivatingPlayer$ Player | Execute$ X").activator,
              TriggerSpec::PlayerFilter::Any);
    EXPECT_EQ(specOf("Mode$ SpellCast | ValidCard$ Card | ValidActivatingPlayer$ Player.Other | Execute$ X").unsupported,
              (QStringList{gate, "trigger-param:SpellCast.ValidActivatingPlayer"}));
    EXPECT_EQ(specOf("Mode$ SpellCast | ValidCard$ Card | OptionalDecider$ Opponent | Execute$ X").unsupported,
              (QStringList{gate, "trigger-param:SpellCast.OptionalDecider"}));
}

TEST(TriggerSpellCast, TurnFilters)
{
    EXPECT_EQ(specOf("Mode$ SpellCast | ValidCard$ Card | Execute$ X").turn, TriggerSpec::TurnFilter::Any);
    const TriggerSpec mine = specOf("Mode$ SpellCast | ValidCard$ Card | PlayerTurn$ True | Execute$ X");
    EXPECT_EQ(mine.turn, TriggerSpec::TurnFilter::YourTurn);
    EXPECT_EQ(mine.unsupported, QStringList{gate});
    const TriggerSpec theirs = specOf("Mode$ SpellCast | ValidCard$ Card | OpponentTurn$ True | Execute$ X");
    EXPECT_EQ(theirs.turn, TriggerSpec::TurnFilter::OpponentTurn);
    EXPECT_EQ(theirs.unsupported, QStringList{gate});
    EXPECT_EQ(specOf("Mode$ SpellCast | ValidCard$ Card | PlayerTurn$ False | Execute$ X").unsupported,
              (QStringList{gate, "trigger-param:SpellCast.Turn"}));
}

TEST(TriggerSpellCast, UnsupportedShapesNameTheirReason)
{
    EXPECT_EQ(specOf("Mode$ SpellCast | ValidCard$ Card.wasCastFromExile | Execute$ X").unsupported,
              (QStringList{gate, "trigger-valid:Card.wasCastFromExile"}));
    EXPECT_EQ(specOf("Mode$ SpellCast | Execute$ X").unsupported, (QStringList{gate, "trigger-valid:(none)"}));
    EXPECT_EQ(specOf("Mode$ SpellCast | ValidCard$ Card | TriggerZones$ Graveyard | Execute$ X").unsupported,
              (QStringList{gate, "trigger-zone:TriggerZones.Graveyard"}));
    EXPECT_EQ(specOf("Mode$ SpellCast | ValidCard$ Card | ActivatorThisTurnCast$ EQ1 | Execute$ X").unsupported,
              (QStringList{gate, "trigger-param:SpellCast.ActivatorThisTurnCast"}));
    EXPECT_EQ(specOf("Mode$ SpellCast | ValidCard$ Card | TargetsValid$ Creature | Execute$ X").unsupported,
              (QStringList{gate, "trigger-param:SpellCast.TargetsValid"}));
}

TEST(TriggerSpellCast, ExecuteLookup)
{
    CardFace face;
    face.svars.insert(QStringLiteral("TrigDraw"), QStringLiteral("DB$ Draw | NumCards$ 1"));
    const ScriptAbility trigger = ScriptAbility::parse("Mode$ SpellCast | ValidCard$ Card.Self | Execute$ TrigDraw");
    const TriggerSpec found = parseSpellCastTrigger(face, trigger);
    EXPECT_EQ(found.unsupported, QStringList{gate});
    EXPECT_EQ(found.executeAbility.api, QStringLiteral("Draw"));
    EXPECT_EQ(found.executeAbility.param(QStringLiteral("NumCards")), QStringLiteral("1"));

    const TriggerSpec missing =
        parseSpellCastTrigger(face, ScriptAbility::parse("Mode$ SpellCast | ValidCard$ Card.Self | Execute$ Nope"));
    EXPECT_EQ(missing.unsupported, (QStringList{gate, "svar-missing:Nope"}));
    EXPECT_FALSE(missing.executeAbility.isValid());
}
