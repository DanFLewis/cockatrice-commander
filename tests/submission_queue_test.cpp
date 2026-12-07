/** @file submission_queue_test.cpp
 *  @brief Tests for the server's submission queue: priority decks and issue reports, validation, limits, file
 *  format, admin list/ack, and the default-on / explicit-off configuration.
 *  @ingroup Tests
 */
#include "submission_queue.h"

#include "gtest/gtest.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

namespace
{
using Status = SubmissionOutcome::Status;

PriorityDeckInput sample(int variant = 0)
{
    PriorityDeckInput in;
    in.deckName = "Brago Flicker";
    in.commander = "Brago, King Eternal";
    in.url = "https://archidekt.com/decks/1";
    in.notes = "Panharmonicon matters most";
    in.decklist = "1 Brago, King Eternal\n1x Sol Ring\n\n2 Island\n";
    if (variant > 0) {
        in.decklist += QString("1 Variant Card %1\n").arg(variant);
    }
    in.userName = "alice";
    return in;
}

QueuedIssueInput issue()
{
    QueuedIssueInput in;
    in.title = "Stack shows twice";
    in.body = "Line one\nLine two\twith tab";
    in.gameId = 42;
    in.clientVersion = "2.99.1";
    in.userName = "alice";
    return in;
}

const QDateTime t0 = QDateTime::fromSecsSinceEpoch(1796000000, Qt::UTC);

QJsonObject readJson(const QString &path)
{
    QFile f(path);
    EXPECT_TRUE(f.open(QIODevice::ReadOnly));
    return QJsonDocument::fromJson(f.readAll()).object();
}
} // namespace

class SubmissionQueueTest : public ::testing::Test
{
protected:
    QTemporaryDir dir;
    SubmissionQueue make(int maxPerDay = 5)
    {
        SubmissionsConfig cfg;
        cfg.queuePath = dir.filePath("subs");
        cfg.maxPerDay = maxPerDay;
        return SubmissionQueue(cfg, "Servatrice-test");
    }
    QStringList files(const QString &sub = QString())
    {
        return QDir(dir.filePath("subs/" + sub)).entryList(QDir::Files);
    }
};

TEST_F(SubmissionQueueTest, DeckIsStoredAsJsonWithServerContext)
{
    auto s = make();
    const auto out = s.submitDeck(sample(), t0);
    ASSERT_EQ(out.status, Status::Ok);
    EXPECT_EQ(out.cardLines, 3);
    EXPECT_TRUE(out.itemId.startsWith("deck-2026"));
    ASSERT_EQ(files(), QStringList{out.itemId + ".json"}); // no leftover .tmp
    const QJsonObject item = readJson(dir.filePath("subs/" + out.itemId + ".json"));
    EXPECT_EQ(item["id"].toString(), out.itemId);
    EXPECT_EQ(item["kind"].toString(), "priority_deck");
    EXPECT_EQ(item["submitter"].toString(), "alice");
    EXPECT_EQ(item["server_version"].toString(), "Servatrice-test");
    EXPECT_EQ(item["created_unix"].toDouble(), 1796000000.0);
    EXPECT_EQ(item["deck_name"].toString(), "Brago Flicker");
    EXPECT_EQ(item["commander"].toString(), "Brago, King Eternal");
    EXPECT_EQ(item["url"].toString(), "https://archidekt.com/decks/1");
    EXPECT_EQ(item["notes"].toString(), "Panharmonicon matters most");
    EXPECT_EQ(item["decklist"].toString(), "1 Brago, King Eternal\n1 Sol Ring\n2 Island");
}

TEST_F(SubmissionQueueTest, NotesAndNameStayOneLine)
{
    auto s = make();
    auto in = sample();
    in.notes = "line one\n# tier: 1\nline\ttwo\x01";
    in.deckName = "Evil\r\n# tier: 1";
    const auto out = s.submitDeck(in, t0);
    ASSERT_EQ(out.status, Status::Ok);
    const QJsonObject item = readJson(dir.filePath("subs/" + out.itemId + ".json"));
    EXPECT_EQ(item["notes"].toString(), "line one # tier: 1 line two");
    EXPECT_EQ(item["deck_name"].toString(), "Evil # tier: 1");
}

TEST_F(SubmissionQueueTest, IdsAreUniqueEvenInTheSameSecond)
{
    auto s = make(0);
    QSet<QString> ids;
    for (int i = 0; i < 20; ++i) {
        const auto out = s.submitDeck(sample(i), t0);
        ASSERT_EQ(out.status, Status::Ok);
        ids.insert(out.itemId);
    }
    EXPECT_EQ(ids.size(), 20);
}

TEST_F(SubmissionQueueTest, BannerCardWinsWhenInDecklistElseCommanderField)
{
    auto s = make(0);
    auto in = sample();
    in.bannerCard = "  sol ring ";
    in.commander = "Someone Else";
    auto out = s.submitDeck(in, t0);
    ASSERT_EQ(out.status, Status::Ok);
    EXPECT_EQ(readJson(dir.filePath("subs/" + out.itemId + ".json"))["commander"].toString(), "sol ring");

    in = sample(1);
    in.bannerCard = "Not In The Deck";
    out = s.submitDeck(in, t0);
    ASSERT_EQ(out.status, Status::Ok);
    EXPECT_EQ(readJson(dir.filePath("subs/" + out.itemId + ".json"))["commander"].toString(), "Brago, King Eternal");

    in = sample(2);
    in.commander.clear();
    in.bannerCard = "Brago, King Eternal";
    EXPECT_EQ(s.submitDeck(in, t0).status, Status::Ok);
}

TEST_F(SubmissionQueueTest, NoCommanderIsInvalidWithAMessage)
{
    auto s = make();
    auto in = sample();
    in.commander = " + ";
    in.bannerCard = "Missing Card";
    const auto out = s.submitDeck(in, t0);
    EXPECT_EQ(out.status, Status::Invalid);
    EXPECT_TRUE(out.message.contains("commander"));
    in.bannerCard.clear();
    in.commander.clear();
    EXPECT_EQ(s.submitDeck(in, t0).status, Status::Invalid);
    EXPECT_TRUE(files().isEmpty());
}

TEST_F(SubmissionQueueTest, PendingExactDuplicateRejectedUntilHandled)
{
    auto s = make(0);
    const auto first = s.submitDeck(sample(), t0);
    ASSERT_EQ(first.status, Status::Ok);
    auto again = sample();
    again.userName = "bob";
    again.deckName = "Renamed";
    again.decklist = "2 island\n1 SOL RING\n1 Brago, King Eternal"; // same cards, other order and case
    const auto dup = s.submitDeck(again, t0.addSecs(5));
    EXPECT_EQ(dup.status, Status::Invalid);
    EXPECT_TRUE(dup.message.contains("already"));
    EXPECT_EQ(files().size(), 1);

    again.decklist += "\n1 One More Card"; // a different deck is fine
    EXPECT_EQ(s.submitDeck(again, t0.addSecs(6)).status, Status::Ok);

    // Once an admin has handled it the same list may come back.
    s.acknowledge({first.itemId});
    EXPECT_EQ(s.submitDeck(sample(), t0.addSecs(7)).status, Status::Ok);
}

TEST_F(SubmissionQueueTest, IssueReportStoredWithContext)
{
    auto s = make();
    const auto out = s.submitIssue(issue(), t0);
    ASSERT_EQ(out.status, Status::Ok);
    EXPECT_TRUE(out.itemId.startsWith("issue-"));
    const QJsonObject item = readJson(dir.filePath("subs/" + out.itemId + ".json"));
    EXPECT_EQ(item["kind"].toString(), "issue_report");
    EXPECT_EQ(item["title"].toString(), "Stack shows twice");
    EXPECT_EQ(item["body"].toString(), "Line one\nLine two\twith tab");
    EXPECT_EQ(item["game_id"].toInt(), 42);
    EXPECT_EQ(item["client_version"].toString(), "2.99.1");
    EXPECT_EQ(item["submitter"].toString(), "alice");
    EXPECT_EQ(item["server_version"].toString(), "Servatrice-test");
    EXPECT_TRUE(item.contains("created"));

    auto noGame = issue();
    noGame.gameId = -1;
    const auto out2 = s.submitIssue(noGame, t0);
    ASSERT_EQ(out2.status, Status::Ok);
    EXPECT_FALSE(readJson(dir.filePath("subs/" + out2.itemId + ".json")).contains("game_id"));
}

TEST_F(SubmissionQueueTest, IssueReportValidation)
{
    auto s = make();
    auto bad = [&](auto mutate) {
        auto in = issue();
        mutate(in);
        return s.submitIssue(in, t0).status;
    };
    EXPECT_EQ(bad([](auto &in) { in.title = " \n"; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.title = QString(121, 't'); }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.body = "  \n"; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.body = QString(8001, 'b'); }), Status::Invalid);
    EXPECT_TRUE(files().isEmpty());
    auto edge = issue();
    edge.title = QString(120, 't');
    edge.body = QString(8000, 'b');
    EXPECT_EQ(s.submitIssue(edge, t0).status, Status::Ok);
}

TEST_F(SubmissionQueueTest, FeatureOffRefusesAndWritesNothing)
{
    SubmissionQueue s{SubmissionsConfig{}, "v"};
    EXPECT_EQ(s.submitDeck(sample(), t0).status, Status::NotConfigured);
    EXPECT_EQ(s.submitIssue(issue(), t0).status, Status::NotConfigured);
    EXPECT_TRUE(s.list().items.isEmpty());
    EXPECT_EQ(s.acknowledge({"deck-x"}).acked, 0);
    EXPECT_FALSE(QDir(dir.filePath("subs")).exists());
}

TEST_F(SubmissionQueueTest, InvalidDeckInputs)
{
    auto s = make();
    auto bad = [&](auto mutate) {
        auto in = sample();
        mutate(in);
        return s.submitDeck(in, t0).status;
    };
    EXPECT_EQ(bad([](auto &in) { in.deckName = " \n"; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.deckName = QString(101, 'a'); }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.url = "javascript:alert(1)"; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.notes = QString(1001, 'n'); }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.decklist = "\n \n"; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.decklist = "Sol Ring"; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.decklist = "0 Sol Ring"; }), Status::Invalid);
    EXPECT_EQ(bad([](auto &in) { in.decklist = "1 # name: x"; }), Status::Invalid);
    EXPECT_TRUE(files().isEmpty());
}

TEST_F(SubmissionQueueTest, CardLineCountBounds)
{
    auto s = make(0);
    auto in = sample();
    in.decklist.clear();
    for (int i = 0; i < 250; ++i) {
        in.decklist += QString("1 Card %1\n").arg(i);
    }
    in.bannerCard = "Card 0";
    EXPECT_EQ(s.submitDeck(in, t0).status, Status::Ok);
    in.decklist += "1 One Too Many\n";
    EXPECT_EQ(s.submitDeck(in, t0).status, Status::Invalid);
}

TEST_F(SubmissionQueueTest, PartnersJoinedWithPlus)
{
    auto s = make();
    auto in = sample();
    in.commander = "Thrasios, Triton Hero  +  Tymna the Weaver";
    const auto out = s.submitDeck(in, t0);
    ASSERT_EQ(out.status, Status::Ok);
    EXPECT_EQ(readJson(dir.filePath("subs/" + out.itemId + ".json"))["commander"].toString(),
              "Thrasios, Triton Hero + Tymna the Weaver");
}

TEST_F(SubmissionQueueTest, RateLimitFivePerAccountPerKind)
{
    auto s = make();
    for (int i = 0; i < 5; ++i) {
        ASSERT_EQ(s.submitDeck(sample(i), t0.addSecs(i)).status, Status::Ok);
    }
    const auto sixth = s.submitDeck(sample(9), t0.addSecs(10));
    EXPECT_EQ(sixth.status, Status::RateLimited);
    EXPECT_GT(sixth.retryAfterSeconds, 0);
    EXPECT_EQ(files().size(), 5);

    // Issue reports have their own allowance.
    for (int i = 0; i < 5; ++i) {
        ASSERT_EQ(s.submitIssue(issue(), t0.addSecs(20 + i)).status, Status::Ok);
    }
    const auto sixthIssue = s.submitIssue(issue(), t0.addSecs(30));
    EXPECT_EQ(sixthIssue.status, Status::RateLimited);
    EXPECT_GT(sixthIssue.retryAfterSeconds, 0);

    auto other = sample(9);
    other.userName = "bob";
    EXPECT_EQ(s.submitDeck(other, t0.addSecs(10)).status, Status::Ok); // per account
    EXPECT_EQ(s.submitDeck(sample(10), t0.addSecs(86400 + 1)).status, Status::Ok); // window slides
}

TEST_F(SubmissionQueueTest, InvalidDoesNotUseAllowance)
{
    auto s = make(1);
    auto bad = sample();
    bad.decklist = "nonsense";
    EXPECT_EQ(s.submitDeck(bad, t0).status, Status::Invalid);
    EXPECT_EQ(s.submitDeck(sample(), t0).status, Status::Ok);
}

TEST_F(SubmissionQueueTest, AdminListShowsPendingOldestFirstWithFullPayload)
{
    auto s = make(0);
    const auto issueOut = s.submitIssue(issue(), t0.addSecs(10));
    const auto deckOut = s.submitDeck(sample(), t0);
    const auto list = s.list();
    ASSERT_EQ(list.items.size(), 2);
    EXPECT_EQ(list.more, 0);
    EXPECT_EQ(list.items[0].id, deckOut.itemId);
    EXPECT_EQ(list.items[0].kind, SubmissionKind::PriorityDeck);
    EXPECT_EQ(list.items[0].created, 1796000000);
    EXPECT_EQ(list.items[0].submitter, "alice");
    const QJsonObject payload = QJsonDocument::fromJson(list.items[0].payloadJson.toUtf8()).object();
    EXPECT_EQ(payload["deck_name"].toString(), "Brago Flicker");
    EXPECT_EQ(payload["decklist"].toString(), "1 Brago, King Eternal\n1 Sol Ring\n2 Island");
    EXPECT_EQ(list.items[1].id, issueOut.itemId);
    EXPECT_EQ(list.items[1].kind, SubmissionKind::IssueReport);
    EXPECT_FALSE(list.items[1].payloadJson.contains('\n')); // compact

    EXPECT_EQ(s.list(1).items.size(), 1);
    EXPECT_EQ(s.list(1).more, 1);
}

TEST_F(SubmissionQueueTest, AckMovesToHandledAndIsIdempotent)
{
    auto s = make(0);
    const auto a = s.submitDeck(sample(), t0);
    const auto b = s.submitIssue(issue(), t0);

    auto result = s.acknowledge({a.itemId, "deck-unknown-00000000", "../escape", ""});
    EXPECT_EQ(result.acked, 1);
    EXPECT_EQ(result.ignored, 3);
    EXPECT_EQ(files(), QStringList{b.itemId + ".json"});
    EXPECT_EQ(files("handled"), QStringList{a.itemId + ".json"});
    ASSERT_EQ(s.list().items.size(), 1);
    EXPECT_EQ(s.list().items[0].id, b.itemId);

    // A rerun with the same ids is safe: nothing moves, nothing fails.
    result = s.acknowledge({a.itemId, b.itemId});
    EXPECT_EQ(result.acked, 1);
    EXPECT_EQ(result.ignored, 1);
    result = s.acknowledge({a.itemId, b.itemId});
    EXPECT_EQ(result.acked, 0);
    EXPECT_EQ(result.ignored, 2);
    EXPECT_TRUE(s.list().items.isEmpty());
    EXPECT_EQ(files("handled").size(), 2);
}

TEST_F(SubmissionQueueTest, ListIgnoresStrayFiles)
{
    auto s = make();
    ASSERT_EQ(s.submitDeck(sample(), t0).status, Status::Ok);
    QFile stray(dir.filePath("subs/notes.json"));
    ASSERT_TRUE(stray.open(QIODevice::WriteOnly));
    stray.write("{ not json");
    stray.close();
    QFile partial(dir.filePath("subs/deck-x.tmp"));
    ASSERT_TRUE(partial.open(QIODevice::WriteOnly));
    partial.close();
    EXPECT_EQ(s.list().items.size(), 1);
}

TEST_F(SubmissionQueueTest, GapReportsAreListedAckedCappedAndNotRateLimited)
{
    SubmissionQueue q = make(1);
    SubmissionsConfig cfg = q.config();
    cfg.maxPendingGaps = 2;
    SubmissionQueue capped(cfg, "Servatrice-test");
    QJsonObject payload;
    payload.insert("game_key", "k");
    QStringList ids;
    for (int i = 0; i < 3; ++i) {
        const SubmissionOutcome o = capped.enqueueGap(payload, t0.addSecs(i));
        ASSERT_EQ(o.status, Status::Ok);
        ids << o.itemId;
    }
    const SubmissionList list = capped.list();
    ASSERT_EQ(list.items.size(), 2);
    EXPECT_EQ(list.items[0].id, ids[1]);
    EXPECT_EQ(list.items[0].kind, SubmissionKind::GapReport);
    EXPECT_EQ(capped.acknowledge({ids[1], ids[0]}).acked, 1); // ids[0] was dropped: ignored
    EXPECT_TRUE(QFile::exists(dir.filePath("subs/handled/" + ids[1] + ".json")));
    EXPECT_EQ(files().size(), 1);
}

TEST_F(SubmissionQueueTest, GapReportRefusedWhenQueueOffOrPayloadEmpty)
{
    SubmissionQueue off{SubmissionsConfig(), "Servatrice-test"};
    QJsonObject payload;
    payload.insert("game_key", "k");
    EXPECT_EQ(off.enqueueGap(payload).status, Status::NotConfigured);
    SubmissionQueue q = make();
    EXPECT_NE(q.enqueueGap(QJsonObject()).status, Status::Ok);
    EXPECT_TRUE(files().isEmpty());
}

TEST(SubmissionsConfigTest, OnByDefaultAtTheDefaultPath)
{
    const auto cfg =
        SubmissionsConfig::fromSettings([](const QString &, const QVariant &d) { return d; }, "/srv/cfg/submissions");
    EXPECT_TRUE(cfg.isEnabled());
    EXPECT_EQ(cfg.queuePath, "/srv/cfg/submissions");
    EXPECT_EQ(cfg.maxPerDay, 5);
}

TEST(SubmissionsConfigTest, ExplicitPathAndLimit)
{
    auto get = [](const QString &key, const QVariant &fallback) {
        if (key == "submissions/queue_path") {
            return QVariant(" /var/queue ");
        }
        if (key == "submissions/max_per_day") {
            return QVariant(2);
        }
        return fallback;
    };
    const auto cfg = SubmissionsConfig::fromSettings(get, "/srv/cfg/submissions");
    EXPECT_EQ(cfg.queuePath, "/var/queue");
    EXPECT_EQ(cfg.maxPerDay, 2);
}

TEST(SubmissionsConfigTest, ExplicitEmptyTurnsItOff)
{
    auto get = [](const QString &key, const QVariant &fallback) {
        return key == "submissions/queue_path" ? QVariant(QString()) : fallback;
    };
    EXPECT_FALSE(SubmissionsConfig::fromSettings(get, "/srv/cfg/submissions").isEnabled());
}
