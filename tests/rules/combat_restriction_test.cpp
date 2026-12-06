// Static lines below are `S:` values as they appear in Forge scripts; the cards are not copied.

#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/combat_restriction.h>

using namespace rules;

namespace
{
CombatRestriction parse(const char *line)
{
    return CombatRestriction::parse(ScriptAbility::parse(QString::fromUtf8(line)));
}

CardFacts creature(bool you = false)
{
    CardFacts facts;
    facts.typesKnown = true;
    facts.types = {"Creature"};
    facts.youControl = you;
    return facts;
}
} // namespace

TEST(CombatRestriction, CantBlockByUnconditional)
{
    const CombatRestriction r = parse("Mode$ CantBlockBy | ValidAttacker$ Card.Self | ValidBlocker$ Creature");
    EXPECT_EQ(r.kind, CombatRestriction::CantBeBlocked);
    EXPECT_TRUE(r.isSupported());
    EXPECT_EQ(r.blocker.matches(creature()), Match::Yes);
}

TEST(CombatRestriction, CantBlockByWithPresenceConditionIsUnsupported)
{
    const CombatRestriction r = parse("Mode$ CantBlockBy | ValidAttacker$ Card.EnchantedBy | IsPresent$ Gate.YouCtrl | "
                                      "Description$ Enchanted creature can't be blocked as long as you control a Gate.");
    EXPECT_EQ(r.kind, CombatRestriction::CantBeBlocked);
    EXPECT_FALSE(r.isSupported());
    EXPECT_TRUE(r.reasons.contains("param:IsPresent"));
}

TEST(CombatRestriction, CantBlockByCheckSVarIsUnsupported)
{
    const CombatRestriction r = parse("Mode$ CantBlockBy | ValidAttacker$ Card.Self | CheckSVar$ JoinedParty | "
                                      "Description$ CARDNAME can't be blocked if you had another Cleric enter.");
    EXPECT_FALSE(r.isSupported());
    EXPECT_TRUE(r.reasons.contains("param:CheckSVar"));
}

TEST(CombatRestriction, CantBlockByUnsupportedSelector)
{
    const CombatRestriction r =
        parse("Mode$ CantBlockBy | EffectZone$ Command | ValidBlocker$ Creature.withCounterP1P1 | "
              "Secondary$ True | Description$ Creatures with +1/+1 counters can't block.");
    EXPECT_EQ(r.kind, CombatRestriction::CantBeBlocked);
    EXPECT_FALSE(r.isSupported());
    EXPECT_TRUE(r.reasons.contains("selector:withCounterP1P1"));
}

TEST(CombatRestriction, CantAttackSimple)
{
    const CombatRestriction r =
        parse("Mode$ CantAttack | ValidCard$ Creature.ControlledBy You | Description$ x");
    EXPECT_EQ(r.kind, CombatRestriction::CantAttack);
    // `ControlledBy You` is not a selector the server knows, so it stays advisory-unsupported.
    EXPECT_FALSE(r.isSupported());
    const CombatRestriction self = parse("Mode$ CantAttack | ValidCard$ Creature.YouCtrl | Description$ x");
    EXPECT_TRUE(self.isSupported());
    EXPECT_EQ(self.attacker.matches(creature(true)), Match::Yes);
    EXPECT_EQ(self.attacker.matches(creature(false)), Match::No);
}

TEST(CombatRestriction, CantAttackWithDefenderFilterIsUnsupported)
{
    const CombatRestriction r =
        parse("Mode$ CantAttack | ValidCard$ Card.Self | Target$ Player.CardOwner | Description$ CARDNAME can't attack its owner.");
    EXPECT_EQ(r.kind, CombatRestriction::CantAttack);
    EXPECT_EQ(r.defender, "Player.CardOwner");
    EXPECT_FALSE(r.isSupported());
}

TEST(CombatRestriction, CantAttackDirectionRuleIsUnsupported)
{
    const CombatRestriction r = parse("Mode$ CantAttack | DefenderNotNearestToYouInChosenDirection$ True | Description$ x");
    EXPECT_EQ(r.kind, CombatRestriction::CantAttack);
    EXPECT_FALSE(r.isSupported());
    EXPECT_TRUE(r.reasons.contains("param:DefenderNotNearestToYouInChosenDirection"));
}

TEST(CombatRestriction, CantBlockSelf)
{
    const CombatRestriction r = parse("Mode$ CantBlock | ValidCard$ Card.Self | Description$ CARDNAME can't block.");
    EXPECT_EQ(r.kind, CombatRestriction::CantBlock);
    EXPECT_TRUE(r.isSupported());
    CardFacts self = creature();
    self.isSource = true;
    EXPECT_EQ(r.blocker.matches(self), Match::Yes);
    EXPECT_EQ(r.blocker.matches(creature()), Match::No);
}

TEST(CombatRestriction, CantBlockWithConditionIsUnsupported)
{
    const CombatRestriction r = parse("Mode$ CantBlock | ValidCard$ Card.Self | Condition$ Threshold | Secondary$ True | Description$ x");
    EXPECT_EQ(r.kind, CombatRestriction::CantBlock);
    EXPECT_FALSE(r.isSupported());
    EXPECT_TRUE(r.reasons.contains("param:Condition"));
}

TEST(CombatRestriction, MustAttackUsesValidCreature)
{
    const CombatRestriction r = parse("Mode$ MustAttack | ValidCreature$ Creature.OppCtrl | Description$ Creatures your opponents control attack each combat if able.");
    EXPECT_EQ(r.kind, CombatRestriction::MustAttack);
    EXPECT_TRUE(r.isSupported());
    EXPECT_EQ(r.attacker.matches(creature(false)), Match::Yes);
    EXPECT_EQ(r.attacker.matches(creature(true)), Match::No);
}

TEST(CombatRestriction, MustAttackSecondaryIsIgnored)
{
    const CombatRestriction r = parse("Mode$ MustAttack | ValidCreature$ Creature | Secondary$ True");
    EXPECT_TRUE(r.isSupported());
}

TEST(CombatRestriction, CantAttackUnlessPaysCost)
{
    const CombatRestriction r = parse("Mode$ CantAttackUnless | ValidCard$ Card.Self | Cost$ 2 | Description$ CARDNAME can't attack or block unless you pay {2}.");
    EXPECT_EQ(r.kind, CombatRestriction::AttackCost);
    EXPECT_TRUE(r.hasCost);
    EXPECT_EQ(r.cost.mana.manaValue(), 2);
    EXPECT_TRUE(r.isSupported());
}

TEST(CombatRestriction, CantAttackUnlessXCostIsUnsupported)
{
    const CombatRestriction r = parse("Mode$ CantAttackUnless | ValidCard$ Card.Self | Cost$ Y | Description$ x");
    EXPECT_EQ(r.kind, CombatRestriction::AttackCost);
    EXPECT_FALSE(r.isSupported());
}

TEST(CombatRestriction, PropagandaStyleIsUnsupported)
{
    const CombatRestriction r = parse("Mode$ CantAttackUnless | IsPresent$ Card.Self+untapped | ValidCard$ Creature | "
                                      "Target$ You,Planeswalker.YouCtrl | Cost$ 1 | Description$ x");
    EXPECT_EQ(r.kind, CombatRestriction::AttackCost);
    EXPECT_EQ(r.defender, "You,Planeswalker.YouCtrl");
    EXPECT_FALSE(r.isSupported());
}

TEST(CombatRestriction, MinMaxBlockerMax)
{
    const CombatRestriction r = parse("Mode$ MinMaxBlocker | ValidCard$ Card.Self | Max$ 1 | Description$ CARDNAME can't be blocked by more than one creature.");
    EXPECT_EQ(r.kind, CombatRestriction::BlockerCount);
    EXPECT_TRUE(r.hasMax);
    EXPECT_FALSE(r.hasMin);
    EXPECT_EQ(r.maxBlockers, 1);
    EXPECT_TRUE(r.isSupported());
}

TEST(CombatRestriction, MinMaxBlockerWithPresenceIsUnsupported)
{
    const CombatRestriction r = parse("Mode$ MinMaxBlocker | ValidCard$ Card.Self | Max$ 1 | IsPresent$ Permanent.YouOwn | "
                                      "PresentZone$ Graveyard | PresentCompare$ GE8 | Secondary$ True | Description$ Descend 8");
    EXPECT_FALSE(r.isSupported());
    EXPECT_TRUE(r.reasons.contains("param:PresentZone"));
}

TEST(CombatRestriction, MinMaxBlockerNeedsACount)
{
    EXPECT_FALSE(parse("Mode$ MinMaxBlocker | ValidCard$ Card.Self").isSupported());
}

TEST(CombatRestriction, CanAttackDefender)
{
    const CombatRestriction r = parse("Mode$ CanAttackDefender | ValidCard$ Card.EnchantedBy | Description$ Enchanted Wall can attack as though it didn't have defender.");
    EXPECT_EQ(r.kind, CombatRestriction::IgnoreDefender);
    EXPECT_TRUE(r.isSupported());
    const CombatRestriction conditional = parse("Mode$ CanAttackDefender | ValidCard$ Card.Self | CheckSVar$ X | Description$ x");
    EXPECT_FALSE(conditional.isSupported());
}

TEST(CombatRestriction, OtherLinesAreNone)
{
    EXPECT_EQ(parse("Mode$ Continuous | Affected$ Creature.YouCtrl | AddPower$ 1").kind, CombatRestriction::None);
    EXPECT_EQ(parse("Mode$ MustBlock | ValidCard$ Card.Self").kind, CombatRestriction::None);
    EXPECT_EQ(parse("AB$ Draw | Cost$ T").kind, CombatRestriction::None);
    EXPECT_EQ(parse("Count$Valid Creature.YouCtrl").kind, CombatRestriction::None);
    EXPECT_FALSE(CombatRestriction().isSupported());
}

TEST(CombatRestriction, TargetYouAndPlaneswalkerAreSupported)
{
    const CombatRestriction prison = parse("Mode$ CantAttackUnless | ValidCard$ Creature | Target$ You | Cost$ 2");
    EXPECT_EQ(prison.kind, CombatRestriction::AttackCost);
    EXPECT_TRUE(prison.isSupported());
    EXPECT_EQ(prison.defenderMask, CombatRestriction::ControllerPlayer);

    const CombatRestriction annex =
        parse("Mode$ CantAttackUnless | ValidCard$ Creature | Target$ You,Planeswalker.YouCtrl | Cost$ 2");
    EXPECT_EQ(annex.kind, CombatRestriction::AttackCost);
    EXPECT_TRUE(annex.isSupported());
    EXPECT_EQ(annex.defenderMask,
              CombatRestriction::ControllerPlayer | CombatRestriction::ControllerPlaneswalker);

    const CombatRestriction perm =
        parse("Mode$ CantAttack | ValidCard$ Creature | Target$ You,Permanent.YouCtrl");
    EXPECT_EQ(perm.kind, CombatRestriction::CantAttack);
    EXPECT_TRUE(perm.isSupported());
    EXPECT_EQ(perm.defenderMask,
              CombatRestriction::ControllerPlayer | CombatRestriction::ControllerPermanent);

    const CombatRestriction bad =
        parse("Mode$ CantAttackUnless | ValidCard$ Creature | Target$ You,Player.IsRemembered | Cost$ 2");
    EXPECT_FALSE(bad.isSupported());
    EXPECT_TRUE(bad.reasons.contains("defender:Player.IsRemembered"));
}

// ---- COMBAT-RESTRICT-2: combined modes ----

TEST(CombatRestriction, CantAttackCantBlockCombined)
{
    const CombatRestriction r = parse("Mode$ CantAttack,CantBlock | ValidCard$ Creature.EnchantedBy | Description$ x");
    EXPECT_EQ(r.kind, CombatRestriction::CantAttack);
    EXPECT_TRUE(r.alsoCantBlock);
    EXPECT_TRUE(r.manualModes.isEmpty());
    EXPECT_TRUE(r.isSupported());
}

TEST(CombatRestriction, CombinedWithCantBeActivatedKeepsActivationManual)
{
    const CombatRestriction r = parse("Mode$ CantAttack,CantBlock,CantBeActivated | ValidCard$ Card.EnchantedBy | "
                                      "ValidSA$ Activated.!ManaAbility | Description$ x");
    EXPECT_TRUE(r.alsoCantBlock);
    EXPECT_EQ(r.manualModes, QStringList{"CantBeActivated"});
    EXPECT_TRUE(r.isSupported());
}

TEST(CombatRestriction, CombinedWithUnknownModeIsUnsupported)
{
    const CombatRestriction r = parse("Mode$ CantAttack,CantBlock,Frobnicate | ValidCard$ Creature");
    EXPECT_FALSE(r.isSupported());
    EXPECT_TRUE(r.reasons.contains("mode:Frobnicate"));
}

TEST(CombatRestriction, CombinedWithConditionStaysUnsupported)
{
    const CombatRestriction r = parse("Mode$ CantAttack,CantBlock | ValidCard$ Card.Self | CheckSVar$ X");
    EXPECT_FALSE(r.isSupported());
}
