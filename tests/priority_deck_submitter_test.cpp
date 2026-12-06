/** @file priority_deck_submitter_test.cpp
 *  @brief Tests for storing player-submitted priority decks: validation, limits, file format, feature off.
 *  @ingroup Tests
 */
#include "priority_deck_submitter.h"

#include "gtest/gtest.h"
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

namespace
{
using Status = PriorityDeckOutcome::Status;

PriorityDeckInput sample()
{
    PriorityDeckInput in;
    in.deckName = "Brago Flicker";
    in.commander = "Brago, King Eternal";
    in.url = "https://archidekt.com/decks/1";
    in.notes = "Panharmonicon matters most";
    in.decklist = "1 Brago, King Eternal\n1x Sol Ring\n\n2 Island\n";
    in.userName = "alice";
    return in;
}

const QDateTime t0 = QDateTime::fromSecsSinceEpoch(1796000000, Qt::UTC);

QString readFile(const QString &path)
{
    QFile f(path);
    EXPECT_TRUE(f.open(QIODevice::ReadOnly));
    return QString::fromUtf8(f.readAll());
}
} // namespace

class PriorityDeckSubmitterTest : public ::testing::Test
{
protected:
    QTemporaryDir dir;
    PriorityDeckSubmitter make(int maxPerDay = 5)
    {
        PriorityDeckConfig cfg;
        cfg.submissionsPath = dir.filePath("subs");
        cfg.maxPerDay = maxPerDay;
        return PriorityDeckSubmitter(cfg);
    }
    QStringList files()
    {
        return QDir(dir.filePath("subs")).entryList(QDir::Files);
    }
};

TEST_F(PriorityDeckSubmitterTest, OkWritesFormattedFile)
{
    auto s = make();
    const auto out = s.submit(sample(), t0);
    ASSERT_EQ(out.status, Status::Ok);
    EXPECT_EQ(out.cardLines, 3);
    ASSERT_EQ(files().size(), 1); // no leftover .tmp
    EXPECT_EQ(files().first(), out.fileName);
    EXPECT_TRUE(out.fileName.startsWith("brago-flicker-"));
    EXPECT_TRUE(out.fileName.endsWith(".txt"));
    EXPECT_EQ(readFile(dir.filePath("subs/" + out.fileName)),
              QString("# name: Brago Flicker\n# commander: Brago, King Eternal\n# url: https://archidekt.com/decks/1\n"
                      "# submitted_by: alice\n# notes: Panharmonicon matters most\n"
                      "1 Brago, King Eternal\n1 Sol Ring\n2 Island\n"));
}

TEST_F(PriorityDeckSubmitterTest, NeverWritesTierAndNotesStayOneLine)
{
    auto s = make();
    auto in = sample();
    in.notes = "line one\n# tier: 1\nline\ttwo\x01";
    in.deckName = "Evil\r\n# tier: 1";
    const auto out = s.submit(in, t0);
    ASSERT_EQ(out.status, Status::Ok);
    const QString text = readFile(dir.filePath("subs/" + out.fileName));
    EXPECT_EQ(text.count('\n'), 8); // 5 headers (name, commander, url, by, notes) + 3 cards
    EXPECT_FALSE(text.contains("\n# tier:"));
    EXPECT_FALSE(text.contains('\x01'));
    EXPECT_TRUE(text.contains("# notes: line one # tier: 1 line two\n"));
}

TEST_F(PriorityDeckSubmitterTest, DuplicateSecondGetsDistinctFilename)
{
    auto s = make();
    const auto a = s.submit(sample(), t0);
    const auto b = s.submit(sample(), t0);
    ASSERT_EQ(a.status, Status::Ok);
    ASSERT_EQ(b.status, Status::Ok);
    EXPECT_NE(a.fileName, b.fileName);
    EXPECT_EQ(files().size(), 2);
}

TEST_F(PriorityDeckSubmitterTest, FeatureOffRefusesAndWritesNothing)
{
    PriorityDeckSubmitter s{PriorityDeckConfig{}};
    EXPECT_EQ(s.submit(sample(), t0).status, Status::NotConfigured);
    EXPECT_FALSE(QDir(dir.filePath("subs")).exists());
}

TEST_F(PriorityDeckSubmitterTest, InvalidInputs)
{
    auto s = make();
    auto bad = [&](auto mutate) {
        auto in = sample();
        mutate(in);
        return s.submit(in, t0).status;
    };
    EXPECT_EQ(bad([](auto &in) { in.deckName = " \n"; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.deckName = QString(101, 'a'); }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.commander = " + "; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.url = "javascript:alert(1)"; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.notes = QString(1001, 'n'); }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.decklist = "\n \n"; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.decklist = "Sol Ring"; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.decklist = "0 Sol Ring"; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.decklist = "1 # name: x"; }), Status::Invalid);
    EXPECT_TRUE(files().isEmpty());
}

TEST_F(PriorityDeckSubmitterTest, CardLineCountBounds)
{
    auto s = make(0);
    auto in = sample();
    in.decklist.clear();
    for (int i = 0; i < 250; ++i) {
        in.decklist += QString("1 Card %1\n").arg(i);
    }
    EXPECT_EQ(s.submit(in, t0).status, Status::Ok);
    in.decklist += "1 One Too Many\n";
    EXPECT_EQ(s.submit(in, t0).status, Status::Invalid);
}

TEST_F(PriorityDeckSubmitterTest, PartnersJoinedWithPlus)
{
    auto s = make();
    auto in = sample();
    in.commander = "Thrasios, Triton Hero  +  Tymna the Weaver";
    const auto out = s.submit(in, t0);
    ASSERT_EQ(out.status, Status::Ok);
    EXPECT_TRUE(readFile(dir.filePath("subs/" + out.fileName))
                    .contains("# commander: Thrasios, Triton Hero + Tymna the Weaver\n"));
}

TEST_F(PriorityDeckSubmitterTest, RateLimitFivePerUserPerDay)
{
    auto s = make();
    for (int i = 0; i < 5; ++i) {
        ASSERT_EQ(s.submit(sample(), t0.addSecs(i)).status, Status::Ok);
    }
    const auto sixth = s.submit(sample(), t0.addSecs(10));
    EXPECT_EQ(sixth.status, Status::RateLimited);
    EXPECT_GT(sixth.retryAfterSeconds, 0);
    EXPECT_EQ(files().size(), 5);

    auto other = sample();
    other.userName = "bob";
    EXPECT_EQ(s.submit(other, t0.addSecs(10)).status, Status::Ok); // per user
    EXPECT_EQ(s.submit(sample(), t0.addSecs(86400 + 1)).status, Status::Ok); // window slides
}

TEST_F(PriorityDeckSubmitterTest, InvalidDoesNotUseAllowance)
{
    auto s = make(1);
    auto bad = sample();
    bad.decklist = "nonsense";
    EXPECT_EQ(s.submit(bad, t0).status, Status::Invalid);
    EXPECT_EQ(s.submit(sample(), t0).status, Status::Ok);
}

TEST(PriorityDeckConfigTest, FromSettings)
{
    auto get = [](const QString &key, const QVariant &fallback) {
        return key == "priority_decks/submissions_path" ? QVariant(" /srv/subs ") : fallback;
    };
    const auto cfg = PriorityDeckConfig::fromSettings(get);
    EXPECT_TRUE(cfg.isEnabled());
    EXPECT_EQ(cfg.submissionsPath, "/srv/subs");
    EXPECT_EQ(cfg.maxPerDay, 5);
    EXPECT_FALSE(PriorityDeckConfig::fromSettings([](const QString &, const QVariant &d) { return d; }).isEnabled());
}
