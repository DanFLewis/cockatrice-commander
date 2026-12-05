// Fixtures are made-up cards written in Forge's script syntax. Forge's own scripts are GPL-3
// and are never copied into this repository.

#include <QFile>
#include <QTemporaryDir>
#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/rules/target_spec.h>
#include <libcockatrice/rules/token_effect.h>
#include <libcockatrice/rules/valid_selector.h>

using namespace rules;

namespace
{

const char *kSpark = "Name:Test Spark\n"
                     "ManaCost:R\n"
                     "Types:Instant\n"
                     "A:SP$ DealDamage | ValidTgts$ Any | NumDmg$ 2 | AILogic$ Burn | SpellDescription$ Two damage.\n"
                     "AI:RemoveDeck:Random\n"
                     "DeckHints:Type$Wizard\n"
                     "Oracle:Test Spark deals 2 damage to any target.\n";

const char *kBuffer = "Name:Test Bannerman\n"
                      "ManaCost:2 W\n"
                      "Types:Creature Human Soldier\n"
                      "PT:2/3\n"
                      "K:Vigilance\n"
                      "S:Mode$ Continuous | Affected$ Creature.Other+YouCtrl | AddPower$ 1 | AddToughness$ 1 | "
                      "Description$ Other creatures you control get +1/+1.\n"
                      "SVar:PlayMain1:TRUE\n"
                      "Oracle:Other creatures you control get +1/+1.\n";

const char *kSplit = "Name:Ember\n"
                     "ManaCost:R\n"
                     "Types:Instant\n"
                     "A:SP$ DealDamage | ValidTgts$ Player | NumDmg$ 1 | SubAbility$ DBDraw | SpellDescription$ x\n"
                     "SVar:DBDraw:DB$ Draw | NumCards$ 1\n"
                     "AlternateMode:Split\n"
                     "Oracle:x\n"
                     "\n"
                     "ALTERNATE\n"
                     "\n"
                     "Name:Frost\n"
                     "ManaCost:U\n"
                     "Types:Instant\n"
                     "A:SP$ Tap | ValidTgts$ Permanent | SpellDescription$ y\n"
                     "Oracle:y\n";

} // namespace

TEST(CardScriptParse, ReadsHeaderAndSplitsOnFirstColonOnly)
{
    const CardScript script = CardScript::parse(QString::fromUtf8(kBuffer) + "SVar:X:Count$Valid Creature.YouCtrl\n");
    ASSERT_EQ(script.faces.size(), 1);
    const CardFace &face = script.faces[0];
    EXPECT_EQ(face.name, "Test Bannerman");
    EXPECT_EQ(face.manaCost, "2 W");
    EXPECT_EQ(face.types, "Creature Human Soldier");
    EXPECT_EQ(face.keywords, QStringList{"Vigilance"});
    EXPECT_EQ(face.svars.value("X"), "Count$Valid Creature.YouCtrl");
    EXPECT_EQ(face.svars.value("PlayMain1"), "TRUE");
    int p = 0, t = 0;
    ASSERT_TRUE(face.basePowerToughness(p, t));
    EXPECT_EQ(p, 2);
    EXPECT_EQ(t, 3);
}

TEST(CardScriptParse, AbilityLineKeepsKindApiAndParams)
{
    const ScriptAbility a = ScriptAbility::parse("SP$ DealDamage | ValidTgts$ Any | NumDmg$ 2");
    EXPECT_EQ(a.kind, "SP");
    EXPECT_EQ(a.api, "DealDamage");
    EXPECT_EQ(a.param("ValidTgts"), "Any");
    EXPECT_EQ(a.param("NumDmg"), "2");
    EXPECT_FALSE(a.has("Defined"));

    const ScriptAbility s = ScriptAbility::parse("Mode$ Continuous | Affected$ Creature.YouCtrl | AddPower$ 1");
    EXPECT_EQ(s.kind, "Mode");
    EXPECT_EQ(s.api, "Continuous");
}

TEST(CardScriptParse, PlainSvarIsNotAnAbility)
{
    EXPECT_FALSE(ScriptAbility::parse("Count$Valid Creature.YouCtrl").isValid());
    EXPECT_FALSE(ScriptAbility::parse("TRUE").isValid());
}

TEST(CardScriptParse, UnknownStarPowerIsNotABase)
{
    CardFace face;
    face.pt = "*/1+*";
    int p = 0, t = 0;
    EXPECT_FALSE(face.basePowerToughness(p, t));
}

TEST(CardScriptParse, IgnoresHintsAndCommentsButRecordsUnknownKeys)
{
    const CardScript script = CardScript::parse(QString::fromUtf8(kSpark) + "# a comment\nMystery:1\n");
    EXPECT_EQ(script.faces[0].unknownKeys, QStringList{"Mystery"});
}

TEST(CardScriptParse, SplitCardHasTwoFacesAndJoinedName)
{
    const CardScript script = CardScript::parse(kSplit);
    ASSERT_EQ(script.faces.size(), 2);
    EXPECT_TRUE(script.isSplit());
    EXPECT_EQ(script.cockatriceName(), "Ember // Frost");
    EXPECT_EQ(script.faceIndex("frost"), 1);
}

TEST(CardScriptParse, CrlfLinesParseTheSame)
{
    QString text = QString::fromUtf8(kSpark);
    text.replace("\n", "\r\n");
    EXPECT_EQ(CardScript::parse(text).faces[0].abilities[0].param("NumDmg"), "2");
}

TEST(CardScriptLibrary, FindsByFaceAndJoinedNameCaseInsensitively)
{
    CardScriptLibrary library;
    library.addScript("e/ember_frost.txt", kSplit);
    library.addScript("t/test_spark.txt", kSpark);
    EXPECT_EQ(library.size(), 2);

    const auto joined = library.find("ember // frost");
    ASSERT_TRUE(joined);
    EXPECT_EQ(joined.face, -1);

    const auto back = library.find("Frost");
    ASSERT_TRUE(back);
    EXPECT_EQ(back.face, 1);
    EXPECT_EQ(back.script, joined.script) << "one parse is cached per file";

    EXPECT_FALSE(library.find("No Such Card"));
}

TEST(ScriptSupport, SimpleSpellIsSupportedIgnoringAiAndText)
{
    const FaceSupport s = checkSupport(CardScript::parse(kSpark).faces[0]);
    ASSERT_EQ(s.abilities.size(), 1);
    EXPECT_TRUE(s.abilities[0].supported) << s.abilities[0].reasons.join(", ").toStdString();
    EXPECT_FALSE(s.vetoed);
}

TEST(ScriptSupport, AdditiveAnthemIsSupported)
{
    const CardFace face = CardScript::parse(kBuffer).faces[0];
    const FaceSupport s = checkSupport(face);
    EXPECT_FALSE(s.vetoed) << s.vetoReasons.join(", ").toStdString();
    EXPECT_TRUE(s.anythingAutomated(face));
}

TEST(ScriptSupport, ChainIsJudgedThroughSubAbilities)
{
    const CardScript script = CardScript::parse(kSplit);
    EXPECT_TRUE(checkSupport(script.faces[0]).abilities[0].supported);

    const FaceSupport frost = checkSupport(script.faces[1]);
    EXPECT_FALSE(frost.abilities[0].supported);
    EXPECT_EQ(frost.abilities[0].reasons, QStringList{"api:Tap"});
}

TEST(ScriptSupport, UnknownParamOrExpressionBlocksTheAbility)
{
    CardFace face;
    face.abilities.append(ScriptAbility::parse("SP$ DealDamage | ValidTgts$ Any | NumDmg$ X | DividedAsYouChoose$ 2"));
    const FaceSupport s = checkSupport(face);
    EXPECT_FALSE(s.abilities[0].supported);
    EXPECT_TRUE(s.abilities[0].reasons.contains("expr:DealDamage.NumDmg"));
    EXPECT_TRUE(s.abilities[0].reasons.contains("param:DealDamage.DividedAsYouChoose"));
}

TEST(ScriptSupport, MissingSubAbilitySvarIsReported)
{
    CardFace face;
    face.abilities.append(ScriptAbility::parse("SP$ Draw | NumCards$ 1 | SubAbility$ DBGone"));
    EXPECT_EQ(checkSupport(face).abilities[0].reasons, QStringList{"svar-missing:DBGone"});
}

TEST(ScriptSupport, ReplacementOrNonAdditiveStaticVetoesTheWholeFace)
{
    CardFace face;
    face.abilities.append(ScriptAbility::parse("SP$ Draw | NumCards$ 1"));
    face.statics.append(ScriptAbility::parse("Mode$ Continuous | Affected$ Creature | SetPower$ 1"));
    face.replacements.append(ScriptAbility::parse("Event$ Moved | ValidCard$ Card.Self"));
    const FaceSupport s = checkSupport(face);
    EXPECT_TRUE(s.vetoed);
    EXPECT_TRUE(s.vetoReasons.contains("static-param:Continuous.SetPower"));
    EXPECT_TRUE(s.vetoReasons.contains("replacement:Moved"));
    EXPECT_FALSE(s.abilities[0].supported) << "a vetoed face runs nothing";
    EXPECT_FALSE(s.anythingAutomated(face));
}

TEST(ScriptSupport, TriggersAreNotRunYet)
{
    CardFace face;
    face.triggers.append(ScriptAbility::parse("Mode$ ChangesZone | Destination$ Battlefield | Execute$ TrigDraw"));
    const FaceSupport s = checkSupport(face);
    ASSERT_EQ(s.abilities.size(), 1);
    EXPECT_FALSE(s.abilities[0].supported);
    EXPECT_EQ(s.abilities[0].source, "T:0");
}

TEST(ScriptSupport, CleanupNoRegenAndSingleTargetCountsAreSupported)
{
    CardFace face;
    face.abilities.append(ScriptAbility::parse("SP$ DestroyAll | ValidCards$ Creature | NoRegen$ True | SubAbility$ DBCleanup"));
    face.abilities.append(ScriptAbility::parse("SP$ Destroy | ValidTgts$ Creature | TargetMin$ 0 | TargetMax$ 1"));
    face.abilities.append(ScriptAbility::parse("SP$ Destroy | ValidTgts$ Creature | TargetMin$ 0 | TargetMax$ 2"));
    face.svars.insert("DBCleanup", "DB$ Cleanup | ClearRemembered$ True");
    const FaceSupport s = checkSupport(face);
    EXPECT_TRUE(s.abilities[0].supported) << s.abilities[0].reasons.join(", ").toStdString();
    EXPECT_TRUE(s.abilities[1].supported) << s.abilities[1].reasons.join(", ").toStdString();
    EXPECT_EQ(s.abilities[2].reasons, QStringList{"targets:many"});
}

TEST(ScriptSupport, DefinedPlayersAndValidCardsAreChecked)
{
    CardFace face;
    face.abilities.append(ScriptAbility::parse("SP$ Draw | NumCards$ 2 | Defined$ Player"));
    face.abilities.append(ScriptAbility::parse("SP$ Draw | NumCards$ 2 | Defined$ Player.controlsCreature"));
    face.abilities.append(ScriptAbility::parse("SP$ DestroyAll | ValidCards$ Creature.cmcLE3"));
    const FaceSupport s = checkSupport(face);
    EXPECT_TRUE(s.abilities[0].supported);
    EXPECT_EQ(s.abilities[1].reasons, QStringList{"defined:Draw.Player.controlsCreature"});
    EXPECT_EQ(s.abilities[2].reasons, QStringList{"valid:cmcLE3"});
}

TEST(ScriptSupport, SingleTargetEffectsAreChecked)
{
    CardFace face;
    const char *lines[] = {
        "SP$ Destroy | NoRegen$ True",
        "SP$ Destroy | ValidTgts$ Creature | SubAbility$ DBBounce",
        "SP$ ChangeZone | Origin$ Graveyard | Destination$ Battlefield | ValidTgts$ Creature",
        "SP$ Destroy | ValidTgts$ Creature.cmcLE3",
        "SP$ DealDamage | ValidTgts$ Creature | NumDmg$ 2",
        "SP$ ChangeZone | Origin$ Battlefield | Destination$ Library | LibraryPosition$ 2 | ValidTgts$ Creature",
        "SP$ ChangeZone | Origin$ Battlefield | Destination$ Library | LibraryPosition$ -1 | ValidTgts$ Creature",
        "SP$ Destroy | ValidTgts$ Creature,Player",
        "SP$ LoseLife | ValidTgts$ Creature | LifeAmount$ 2",
        "SP$ DealDamage | ValidTgts$ Opponent | NumDmg$ 2 | NoPrevention$ True",
        "SP$ DealDamage | ValidTgts$ Opponent",
    };
    for (const char *line : lines) {
        face.abilities.append(ScriptAbility::parse(line));
    }
    face.svars.insert("DBBounce", "DB$ ChangeZone | Origin$ Battlefield | Destination$ Hand | ValidTgts$ Creature");
    const FaceSupport s = checkSupport(face);
    EXPECT_EQ(s.abilities[0].reasons, QStringList{"targets:none"});
    EXPECT_EQ(s.abilities[1].reasons, QStringList{"targets:many"}) << "arrows give one target per spell";
    EXPECT_EQ(s.abilities[2].reasons,
              (QStringList{"zone:ChangeZone.Origin.Graveyard", "zone:ChangeZone.Destination.Battlefield"}));
    EXPECT_EQ(s.abilities[3].reasons, QStringList{"valid:cmcLE3"});
    EXPECT_EQ(s.abilities[4].reasons, QStringList{"damage:cards-only"});
    EXPECT_EQ(s.abilities[5].reasons, QStringList{"expr:ChangeZone.LibraryPosition"});
    EXPECT_TRUE(s.abilities[6].supported) << s.abilities[6].reasons.join(", ").toStdString();
    EXPECT_EQ(s.abilities[7].reasons, QStringList{"valid:Player"});
    EXPECT_EQ(s.abilities[8].reasons, QStringList{"valid:Creature"});
    EXPECT_TRUE(s.abilities[9].supported) << s.abilities[9].reasons.join(", ").toStdString();
    EXPECT_EQ(s.abilities[10].reasons, QStringList{"expr:DealDamage.NumDmg"}) << "no damage amount";
}

namespace
{
CardFacts known(const QStringList &types, bool youControl = true)
{
    CardFacts c;
    c.typesKnown = true;
    c.types = types;
    c.youControl = youControl;
    return c;
}
} // namespace

TEST(ValidSelector, MatchesTypesAlternativesAndProperties)
{
    const CardFacts bear = known({"Creature", "Bear"});
    const CardFacts land = known({"Basic", "Land", "Island"}, false);
    const CardFacts relic = known({"Artifact"});

    EXPECT_EQ(ValidSelector::parse("Creature").matches(bear), Match::Yes);
    EXPECT_EQ(ValidSelector::parse("Creature").matches(land), Match::No);
    EXPECT_EQ(ValidSelector::parse("Artifact,Enchantment").matches(relic), Match::Yes);
    EXPECT_EQ(ValidSelector::parse("Permanent.nonLand").matches(land), Match::No);
    EXPECT_EQ(ValidSelector::parse("Permanent.nonLand").matches(bear), Match::Yes);
    EXPECT_EQ(ValidSelector::parse("Land.nonBasic").matches(land), Match::No);
    EXPECT_EQ(ValidSelector::parse("Permanent.nonLand+OppCtrl").matches(bear), Match::No);
    EXPECT_EQ(ValidSelector::parse("Island").matches(land), Match::Yes);

    CardFacts tapped = bear;
    tapped.tapped = true;
    EXPECT_EQ(ValidSelector::parse("Creature.tapped").matches(tapped), Match::Yes);
    EXPECT_EQ(ValidSelector::parse("Creature.untapped").matches(tapped), Match::No);
}

TEST(ValidSelector, UnknownTypesGiveUnknownUnlessSettled)
{
    CardFacts token; // no script: the server only knows it has P/T
    token.types = {"Creature"};
    token.youControl = true;
    EXPECT_EQ(ValidSelector::parse("Creature").matches(token), Match::Yes);
    EXPECT_EQ(ValidSelector::parse("Goblin").matches(token), Match::Unknown);
    EXPECT_EQ(ValidSelector::parse("Creature.nonArtifact").matches(token), Match::Unknown);
    EXPECT_EQ(ValidSelector::parse("Permanent").matches(token), Match::Yes);
    EXPECT_EQ(ValidSelector::parse("Creature.OppCtrl").matches(token), Match::No) << "a settled No wins";
}

TEST(ValidSelector, ReportsWhatItCannotEvaluate)
{
    EXPECT_TRUE(ValidSelector::parse("Permanent.nonLand+OppCtrl").isSupported());
    EXPECT_EQ(ValidSelector::parse("Creature.powerGE3").unsupported, QStringList{"powerGE3"});
    EXPECT_EQ(ValidSelector::parse("Creature.Green").unsupported, QStringList{"Green"});
    EXPECT_FALSE(ValidSelector::parse("Player").isSupported());
}

TEST(TargetSpec, SplitsPlayersFromCards)
{
    const TargetSpec player = TargetSpec::parse("Player");
    EXPECT_EQ(player.players, TargetSpec::Any);
    EXPECT_FALSE(player.hasCards);
    EXPECT_TRUE(player.isSupported());

    EXPECT_EQ(TargetSpec::parse("Opponent").players, TargetSpec::OpponentsOnly);
    EXPECT_EQ(TargetSpec::parse("Player.Opponent").players, TargetSpec::OpponentsOnly);

    const TargetSpec any = TargetSpec::parse("Any");
    EXPECT_EQ(any.players, TargetSpec::Any);
    EXPECT_TRUE(any.hasCards);
    EXPECT_TRUE(any.isSupported());
    EXPECT_EQ(any.cards.matches(known({"Creature", "Bear"})), Match::Yes);
    EXPECT_EQ(any.cards.matches(known({"Legendary", "Planeswalker"})), Match::Yes);
    EXPECT_EQ(any.cards.matches(known({"Land"})), Match::No);

    const TargetSpec mixed = TargetSpec::parse("Creature,Player");
    EXPECT_EQ(mixed.players, TargetSpec::Any);
    EXPECT_TRUE(mixed.hasCards);
    EXPECT_EQ(mixed.cardTerms, QStringList{"Creature"});
    EXPECT_TRUE(mixed.isSupported());

    const TargetSpec cards = TargetSpec::parse("Creature.OppCtrl");
    EXPECT_EQ(cards.players, TargetSpec::None);
    EXPECT_EQ(cards.cards.matches(known({"Creature"}, false)), Match::Yes);
    EXPECT_EQ(cards.cards.matches(known({"Creature"}, true)), Match::No);

    EXPECT_EQ(TargetSpec::parse("Player.Other").unsupported, QStringList{"Player.Other"});
    EXPECT_EQ(TargetSpec::parse("Creature.cmcLE3").unsupported, QStringList{"cmcLE3"});
}

namespace
{
const char *kSoldier = "Name:Test Soldier Token\nManaCost:no cost\nColors:white\nTypes:Creature Soldier\nPT:1/1\nOracle:\n";
const char *kRainbow = "Name:Test Rainbow Token\nManaCost:no cost\nColors:red,green\nTypes:Creature Spirit\nPT:2/2\n"
                       "K:Flying\nK:Haste\nOracle:Quick and high.\n";
const char *kRock = "Name:Test Rock\nManaCost:no cost\nTypes:Artifact Rock\nOracle:Just a rock.\n";
const char *kHamlet = "Name:Test Hamlet\nManaCost:no cost\nColors:green\nTypes:Land Forest\nOracle:\n";
} // namespace

TEST(TokenEffectParse, SingleScriptDefaultsToOneUntapped)
{
    const TokenEffect effect = TokenEffect::parse(ScriptAbility::parse("SP$ Token | TokenScript$ w_1_1_test | Cost$ 1 W"));
    EXPECT_TRUE(effect.unsupported.isEmpty());
    EXPECT_EQ(effect.scripts, QStringList{"w_1_1_test"});
    EXPECT_EQ(effect.amount, 1);
    EXPECT_FALSE(effect.tapped);
}

TEST(TokenEffectParse, ListAmountAndTapped)
{
    const TokenEffect effect = TokenEffect::parse(ScriptAbility::parse(
        "DB$ Token | TokenScript$ a_1_1_x, b_2_2_y | TokenAmount$ 3 | TokenOwner$ You | TokenTapped$ True | AILogic$ Z"));
    EXPECT_TRUE(effect.unsupported.isEmpty());
    EXPECT_EQ(effect.scripts, (QStringList{"a_1_1_x", "b_2_2_y"}));
    EXPECT_EQ(effect.amount, 3);
    EXPECT_TRUE(effect.tapped);
}

TEST(TokenEffectParse, UnsupportedPartsAreNamed)
{
    auto reasons = [](const char *text) { return TokenEffect::parse(ScriptAbility::parse(text)).unsupported; };
    EXPECT_EQ(reasons("SP$ Token | TokenScript$ a | RememberTokens$ True"), QStringList{"token-param:RememberTokens"});
    EXPECT_EQ(reasons("SP$ Token | TokenScript$ a | TokenOwner$ Opponent"), QStringList{"token-owner:Opponent"});
    EXPECT_EQ(reasons("SP$ Token | TokenScript$ a | TokenAmount$ X"), QStringList{"expr:Token.TokenAmount"});
    EXPECT_EQ(reasons("SP$ Token | TokenScript$ a | TokenAmount$ 0"), QStringList{"expr:Token.TokenAmount"});
    EXPECT_EQ(reasons("SP$ Token | TokenAmount$ 2"), QStringList{"token-script:"});
    EXPECT_EQ(reasons("SP$ Token | TokenScript$ a b!"), QStringList{"token-script:a b!"});
    EXPECT_EQ(reasons("SP$ Token | TokenScript$ a | TokenPower$ 3 | TokenToughness$ 3"),
              (QStringList{"token-param:TokenPower", "token-param:TokenToughness"}));
}

TEST(ScriptSupport, TokenSpellIsSupportedAloneAndAfterDraw)
{
    CardFace face;
    face.abilities.append(ScriptAbility::parse("SP$ Token | TokenScript$ w_1_1_test | TokenAmount$ 2"));
    face.abilities.append(ScriptAbility::parse("SP$ Draw | NumCards$ 1 | SubAbility$ DBToken"));
    face.abilities.append(ScriptAbility::parse("SP$ Draw | NumCards$ 1 | SubAbility$ DBBad"));
    face.svars.insert("DBToken", "DB$ Token | TokenScript$ w_1_1_test");
    face.svars.insert("DBBad", "DB$ Token | TokenScript$ w_1_1_test | TokenAttacking$ True");
    const FaceSupport s = checkSupport(face);
    EXPECT_TRUE(s.abilities[0].supported) << s.abilities[0].reasons.join(", ").toStdString();
    EXPECT_TRUE(s.abilities[1].supported) << s.abilities[1].reasons.join(", ").toStdString();
    EXPECT_EQ(s.abilities[2].reasons, QStringList{"token-param:TokenAttacking"});
}

TEST(TokenAppearance, ColorsPtAnnotationAndRow)
{
    const CardScript soldier = CardScript::parse(kSoldier);
    TokenAppearance look = tokenAppearance(soldier.faces[0]);
    EXPECT_EQ(look.name, "Test Soldier Token");
    EXPECT_EQ(look.color, "w");
    EXPECT_EQ(look.pt, "1/1");
    EXPECT_TRUE(look.annotation.isEmpty());
    EXPECT_EQ(look.row, 2);

    look = tokenAppearance(CardScript::parse(kRainbow).faces[0]);
    EXPECT_EQ(look.color, "m");
    EXPECT_EQ(look.annotation, "Flying, Haste\nQuick and high.");

    look = tokenAppearance(CardScript::parse(kRock).faces[0]);
    EXPECT_TRUE(look.color.isEmpty());
    EXPECT_TRUE(look.pt.isEmpty());
    EXPECT_EQ(look.row, 1);
    EXPECT_EQ(look.annotation, "Just a rock.");

    EXPECT_EQ(tokenAppearance(CardScript::parse(kHamlet).faces[0]).row, 0);
}

TEST(CardScriptLibrary, FindsTokensByFileNameNotName)
{
    CardScriptLibrary library;
    library.addTokenScript("w_1_1_soldier", kSoldier);
    library.addTokenScript("W_1_1_Soldier_Alt", kSoldier); // same Name:, different file
    EXPECT_EQ(library.tokenCount(), 2);
    ASSERT_TRUE(library.findToken("W_1_1_SOLDIER"));
    EXPECT_EQ(library.findToken("w_1_1_soldier")->faces[0].name, "Test Soldier Token");
    EXPECT_TRUE(library.findToken("w_1_1_soldier_alt"));
    EXPECT_FALSE(library.findToken("Test Soldier Token"));
    EXPECT_FALSE(library.findToken("nothing"));
    EXPECT_FALSE(library.find("Test Soldier Token")); // tokens are not cards
}

TEST(CardScriptLibrary, IndexTokensReadsAFolder)
{
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    for (const char *name : {"x_1_1_one.txt", "y_2_2_two.txt"}) {
        QFile file(dir.filePath(name));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write(kSoldier);
    }
    CardScriptLibrary library;
    EXPECT_EQ(library.indexTokens(dir.path()), 2);
    EXPECT_TRUE(library.findToken("x_1_1_one"));
    EXPECT_TRUE(library.findToken("Y_2_2_TWO"));
    EXPECT_FALSE(library.findToken("z"));
    EXPECT_EQ(library.indexTokens(dir.filePath("missing")), 0);
}
