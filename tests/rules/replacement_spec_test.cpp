#include <gtest/gtest.h>
#include <libcockatrice/rules/replacement_spec.h>

using namespace rules;

namespace
{
CardFace face(const QString &line, const QString &svar = {})
{
    CardFace f;
    f.replacements.append(ScriptAbility::parse(line));
    if (!svar.isEmpty()) {
        f.svars.insert("Redir", svar);
    }
    return f;
}

ReplacementSpec parse(const CardFace &f)
{
    return ReplacementSpec::parse(f, f.replacements[0]);
}

/// A supported redirect is the GraveyardRedirect kind (applied by the server's replacement layer); anything the
/// parser described but could not support stays Unsupported and manual.
void expectStillManual(const ReplacementSpec &s)
{
    if (s.redirect.supported()) {
        EXPECT_EQ(s.kind, ReplacementSpec::GraveyardRedirect);
        EXPECT_TRUE(s.isApplied());
    } else {
        EXPECT_EQ(s.kind, ReplacementSpec::Unsupported);
        EXPECT_FALSE(s.isApplied());
    }
    EXPECT_FALSE(s.isInert());
}

const char *kSelf = "Event$ Moved | ValidCard$ Card.Self | Destination$ Graveyard | ReplaceWith$ Redir";
} // namespace

TEST(ReplacementRedirect, SelfDiesToExile)
{
    const CardFace f = face(kSelf, "DB$ ChangeZone | Hidden$ True | Origin$ All | Destination$ Exile | Defined$ ReplacedCard");
    const ReplacementSpec s = parse(f);
    expectStillManual(s);
    EXPECT_TRUE(s.redirect.present);
    EXPECT_TRUE(s.redirect.selfOnly);
    EXPECT_EQ(s.redirect.newDestination, "Exile");
    EXPECT_TRUE(s.redirect.supported()) << s.redirect.reasons.join(",").toStdString();
    EXPECT_EQ(s.label, "Moved.Redir");
    EXPECT_EQ(s.reason(), "replacement:Moved.Redir");
    EXPECT_EQ(s.events, int(ReplacementSpec::MoveEvent));
    EXPECT_TRUE(s.selfOnly);
}

TEST(ReplacementRedirect, SelfDiesToHandAndLibrary)
{
    const ReplacementSpec hand = parse(face(kSelf, "DB$ ChangeZone | Destination$ Hand | Defined$ ReplacedCard"));
    expectStillManual(hand);
    EXPECT_TRUE(hand.redirect.supported());
    EXPECT_EQ(hand.redirect.newDestination, "Hand");

    const ReplacementSpec top = parse(face(kSelf, "DB$ ChangeZone | Destination$ Library | Defined$ ReplacedCard"));
    expectStillManual(top);
    EXPECT_TRUE(top.redirect.supported());
    EXPECT_EQ(top.redirect.newDestination, "Library");
    EXPECT_EQ(top.redirect.libraryPosition, 0);

    const ReplacementSpec bottom =
        parse(face(kSelf, "DB$ ChangeZone | Destination$ Library | LibraryPosition$ -1 | Defined$ ReplacedCard"));
    expectStillManual(bottom);
    EXPECT_TRUE(bottom.redirect.supported());
    EXPECT_EQ(bottom.redirect.libraryPosition, -1);

    const ReplacementSpec odd = parse(face(kSelf, "DB$ ChangeZone | Destination$ Library | LibraryPosition$ 3 | Defined$ ReplacedCard"));
    EXPECT_TRUE(odd.redirect.present);
    EXPECT_FALSE(odd.redirect.supported());
}

TEST(ReplacementRedirect, GlobalGraveyardToExile)
{
    const CardFace f = face("Event$ Moved | ActiveZones$ Battlefield | Destination$ Graveyard | ValidCard$ Card | ReplaceWith$ Redir",
                            "DB$ ChangeZone | Hidden$ True | Origin$ All | Destination$ Exile | Defined$ ReplacedCard");
    const ReplacementSpec s = parse(f);
    expectStillManual(s);
    EXPECT_TRUE(s.redirect.present);
    EXPECT_FALSE(s.redirect.selfOnly);
    EXPECT_FALSE(s.redirect.ownerFilterOpponent);
    EXPECT_TRUE(s.redirect.validCard.isSupported());
    EXPECT_TRUE(s.redirect.supported()) << s.redirect.reasons.join(",").toStdString();

    const CardFace graveyardZone =
        face("Event$ Moved | ActiveZones$ Graveyard | Destination$ Graveyard | ValidCard$ Card | ReplaceWith$ Redir",
             "DB$ ChangeZone | Destination$ Exile | Defined$ ReplacedCard");
    EXPECT_FALSE(parse(graveyardZone).redirect.supported());

    const CardFace plain = face("Event$ Moved | Destination$ Graveyard | ValidCard$ Card | ReplaceWith$ Redir",
                                "DB$ ChangeZone | Destination$ Exile | Defined$ ReplacedCard");
    const ReplacementSpec p = parse(plain);
    expectStillManual(p);
    EXPECT_TRUE(p.redirect.supported());
    EXPECT_EQ(p.redirect.validCard.matches(CardFacts{}), Match::Yes);
}

TEST(ReplacementRedirect, OpponentOnlyVariant)
{
    const CardFace f = face("Event$ Moved | Destination$ Graveyard | ValidCard$ Card.OppOwn | ReplaceWith$ Redir",
                            "DB$ ChangeZone | Destination$ Exile | Defined$ ReplacedCard");
    const ReplacementSpec s = parse(f);
    expectStillManual(s);
    EXPECT_TRUE(s.redirect.present);
    EXPECT_TRUE(s.redirect.ownerFilterOpponent);
    EXPECT_TRUE(s.redirect.supported());
    CardFacts mine;
    mine.ownerKnown = true;
    mine.youOwn = true;
    EXPECT_EQ(s.redirect.validCard.matches(mine), Match::No);
    mine.youOwn = false;
    EXPECT_EQ(s.redirect.validCard.matches(mine), Match::Yes);

    // Leyline of the Void's `!token` is not a selector part the server evaluates: described, not supported.
    const CardFace leyline = face("Event$ Moved | Destination$ Graveyard | ValidCard$ Card.!token+OppOwn | ReplaceWith$ Redir",
                                  "DB$ ChangeZone | Destination$ Exile | Defined$ ReplacedCard");
    const ReplacementSpec l = parse(leyline);
    expectStillManual(l);
    EXPECT_TRUE(l.redirect.ownerFilterOpponent);
    EXPECT_FALSE(l.redirect.supported());
}

TEST(ReplacementRedirect, ExtrasGoIntoReasons)
{
    const QString body = "DB$ ChangeZone | Destination$ Exile | Defined$ ReplacedCard";
    const ReplacementSpec cond = parse(face(QString(kSelf) + " | ConditionPresent$ Card.Self+counters_GE1_P1P1", body));
    expectStillManual(cond);
    EXPECT_TRUE(cond.redirect.present);
    EXPECT_FALSE(cond.redirect.supported());
    EXPECT_TRUE(cond.redirect.reasons.contains("param.ConditionPresent"));

    const ReplacementSpec optional = parse(face(QString(kSelf) + " | Optional$ True", body));
    EXPECT_FALSE(optional.redirect.supported());
    EXPECT_TRUE(optional.redirect.reasons.contains("param.Optional"));

    const ReplacementSpec lki = parse(face(QString(kSelf) + " | ValidLKI$ Creature.counters_GE1_P1P1", body));
    EXPECT_FALSE(lki.redirect.supported());
    EXPECT_TRUE(lki.redirect.reasons.contains("param.ValidLKI"));

    const ReplacementSpec shuffle =
        parse(face(kSelf, "DB$ ChangeZone | Destination$ Library | Defined$ ReplacedCard | Shuffle$ True"));
    EXPECT_TRUE(shuffle.redirect.present);
    EXPECT_FALSE(shuffle.redirect.supported());
    EXPECT_TRUE(shuffle.redirect.reasons.contains("body.Shuffle"));

    const ReplacementSpec battlefield = parse(face(kSelf, "DB$ ChangeZone | Destination$ Battlefield | Defined$ ReplacedCard"));
    EXPECT_FALSE(battlefield.redirect.supported());
    EXPECT_TRUE(battlefield.redirect.reasons.contains("destination.Battlefield"));

    const ReplacementSpec colour = parse(face("Event$ Moved | Destination$ Graveyard | ValidCard$ Card.Red | ReplaceWith$ Redir", body));
    EXPECT_TRUE(colour.redirect.present);
    EXPECT_FALSE(colour.redirect.supported());
    expectStillManual(colour);
}

TEST(ReplacementRedirect, OtherLinesHaveNoRedirect)
{
    const CardFace tapped = face("Event$ Moved | ValidCard$ Card.Self | Destination$ Battlefield | ReplaceWith$ Redir",
                                 "DB$ Tap | Defined$ Self | ETB$ True");
    const ReplacementSpec t = parse(tapped);
    EXPECT_FALSE(t.redirect.present);
    EXPECT_EQ(t.kind, ReplacementSpec::SelfEntersTapped);
    EXPECT_TRUE(t.isApplied());

    // A battlefield-destination ChangeZone is not a graveyard redirect.
    const ReplacementSpec bf = parse(face("Event$ Moved | ValidCard$ Card.Self | Destination$ Battlefield | ReplaceWith$ Redir",
                                          "DB$ ChangeZone | Destination$ Exile | Defined$ ReplacedCard"));
    EXPECT_FALSE(bf.redirect.present);
    expectStillManual(bf);

    const ReplacementSpec damage = parse(face("Event$ DamageDone | ValidTarget$ Card.Self | Prevent$ True"));
    EXPECT_FALSE(damage.redirect.present);
    expectStillManual(damage);
    EXPECT_EQ(damage.reason(), "replacement:DamageDone.Prevent");

    const ReplacementSpec noBody = parse(face(kSelf));
    EXPECT_FALSE(noBody.redirect.present);
    expectStillManual(noBody);

    const ReplacementSpec otherDefined = parse(face(kSelf, "DB$ ChangeZone | Destination$ Exile | Defined$ Self"));
    EXPECT_FALSE(otherDefined.redirect.present);

    EXPECT_FALSE(ReplacementSpec::parse(CardFace(), ScriptAbility()).redirect.present);
}

TEST(ReplacementRedirect, ExistingFieldsUnchanged)
{
    const CardFace f = face("Event$ Moved | ValidCard$ Card.Self | Origin$ Battlefield | Destination$ Graveyard | ReplaceWith$ Redir",
                            "DB$ ChangeZone | Destination$ Exile | Defined$ ReplacedCard");
    const ReplacementSpec s = parse(f);
    expectStillManual(s);
    EXPECT_EQ(s.event, "Moved");
    EXPECT_EQ(s.label, "Moved.Redir");
    EXPECT_EQ(s.events, int(ReplacementSpec::MoveEvent));
    EXPECT_EQ(s.origins, QStringList{"Battlefield"});
    EXPECT_EQ(s.destinations, QStringList{"Graveyard"});
    EXPECT_TRUE(s.redirect.supported());
    EXPECT_TRUE(s.matchesMove("Battlefield", "Graveyard"));
    EXPECT_FALSE(s.matchesMove("Battlefield", "Exile"));
    EXPECT_FALSE(s.matchesMove("Hand", "Graveyard"));
    EXPECT_TRUE(s.matchesMove(QString(), "Graveyard"));
}
