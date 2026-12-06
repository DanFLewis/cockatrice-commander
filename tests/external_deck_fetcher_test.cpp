/** @file external_deck_fetcher_test.cpp
 *  @brief Tests for fetching public Archidekt/Moxfield decks: URL allowlist, parsers, status mapping, cache, limits.
 *  No network: fixtures are written from the documented JSON shapes and the transport is faked.
 *  @ingroup Tests
 */
#include "external_deck_fetcher.h"

#include "gtest/gtest.h"
#include <QFile>

namespace
{
using Status = ExternalDeckOutcome::Status;

QByteArray fixture(const char *name)
{
    QFile file(QString::fromLatin1(DECK_SYNC_FIXTURES) + QLatin1Char('/') + QString::fromLatin1(name));
    EXPECT_TRUE(file.open(QIODevice::ReadOnly)) << name;
    return file.readAll();
}

ExternalDeckFetcher::HttpReply http(int status, const QByteArray &body = {}, const QString &type = "application/json")
{
    ExternalDeckFetcher::HttpReply reply;
    reply.status = status;
    reply.body = body;
    reply.contentType = type;
    return reply;
}

ExternalDeckRef refFor(const QString &provider)
{
    return *ExternalDeckFetcher::parseUrl(provider == "archidekt" ? "https://archidekt.com/decks/1"
                                                                  : "https://moxfield.com/decks/abc");
}

/// A transport that records requested URLs and answers from a queue.
struct FakeSite
{
    QList<QUrl> urls;
    QList<ExternalDeckFetcher::HttpReply> answers;
    ExternalDeckFetcher::Transport transport()
    {
        return [this](const QUrl &url, ExternalDeckFetcher::Reply reply) {
            urls.append(url);
            reply(answers.isEmpty() ? http(0) : answers.takeFirst());
        };
    }
};

ExternalDeckOutcome fetch(ExternalDeckFetcher &fetcher, const QString &user, const QString &url)
{
    ExternalDeckOutcome result;
    int calls = 0;
    fetcher.submit(user, url, [&](const ExternalDeckOutcome &outcome) {
        result = outcome;
        ++calls;
    });
    EXPECT_EQ(calls, 1);
    return result;
}
} // namespace

TEST(ExternalDeckUrl, AcceptsTheTwoShapes)
{
    auto a = ExternalDeckFetcher::parseUrl("https://archidekt.com/decks/1234567/some-deck-name");
    ASSERT_TRUE(a);
    EXPECT_EQ(a->provider, "archidekt");
    EXPECT_EQ(a->id, "1234567");
    EXPECT_EQ(a->apiUrl.toString(), "https://archidekt.com/api/decks/1234567/");

    auto m = ExternalDeckFetcher::parseUrl("  http://www.Moxfield.com/decks/Ab_c-9?utm=1  ");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->provider, "moxfield");
    EXPECT_EQ(m->id, "Ab_c-9");
    EXPECT_EQ(m->apiUrl.toString(), "https://api.moxfield.com/v2/decks/all/Ab_c-9");

    EXPECT_TRUE(ExternalDeckFetcher::parseUrl("moxfield.com/decks/abc/primer"));
    EXPECT_TRUE(ExternalDeckFetcher::parseUrl("archidekt.com/decks/5#top"));
}

TEST(ExternalDeckUrl, RejectsHostileAndOtherShapes)
{
    const char *bad[] = {
        "",
        "https://evil.com/decks/1",
        "https://archidekt.com.evil.com/decks/1",
        "https://evilarchidekt.com/decks/1",
        "https://archidekt.com@evil.com/decks/1",
        "https://evil.com@archidekt.com/decks/1",
        "https://archidekt.com:8080/decks/1",
        "https://moxfield.com:443/decks/abc",
        "https://api.moxfield.com/v2/decks/all/abc",
        "https://archidekt.com/api/decks/1/",
        "https://archidekt.com/decks/abc",
        "https://archidekt.com/decks/",
        "https://archidekt.com/decks/1%2f..%2f..%2fadmin",
        "https://archidekt.com/decks/1234567890123",
        "https://moxfield.com/decks/abc%2fx",
        "https://moxfield.com/decks/../etc",
        "https://moxfield.com/decks/abc..",
        "https://moxfield.com/decks/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
        "https://moxfield.com/users/abc",
        "ftp://archidekt.com/decks/1",
        "javascript:https://archidekt.com/decks/1",
        "//archidekt.com/decks/1",
        "https://archidekt.com\\@evil.com/decks/1",
        "https://archidekt.com/decks/1 https://evil.com",
        "https://archidekt.com/decks/1\nhttps://evil.com",
        "http://127.0.0.1/decks/1",
        "https://localhost/decks/1",
        "https://xn--archidekt.com/decks/1",
    };
    for (const char *url : bad) {
        EXPECT_FALSE(ExternalDeckFetcher::parseUrl(QString::fromUtf8(url))) << url;
    }
    EXPECT_FALSE(ExternalDeckFetcher::parseUrl(QString::fromUtf8("https://archidekt.com/decks/1\u202e")));
    EXPECT_FALSE(ExternalDeckFetcher::parseUrl(QString(400, 'a')));
}

TEST(ExternalDeckUrl, RedirectsStayOnTheSameHostAndApiPath)
{
    const QUrl archidekt("https://archidekt.com/api/decks/1/");
    EXPECT_TRUE(ExternalDeckFetcher::redirectTarget(archidekt, "/api/decks/1").isValid());
    EXPECT_TRUE(ExternalDeckFetcher::redirectTarget(archidekt, "https://archidekt.com/api/decks/2/").isValid());
    EXPECT_FALSE(ExternalDeckFetcher::redirectTarget(archidekt, "https://evil.com/api/decks/1/").isValid());
    EXPECT_FALSE(ExternalDeckFetcher::redirectTarget(archidekt, "http://archidekt.com/api/decks/1/").isValid());
    EXPECT_FALSE(ExternalDeckFetcher::redirectTarget(archidekt, "https://archidekt.com:8443/api/decks/1/").isValid());
    EXPECT_FALSE(ExternalDeckFetcher::redirectTarget(archidekt, "https://archidekt.com@evil.com/api/decks/1/").isValid());
    EXPECT_FALSE(ExternalDeckFetcher::redirectTarget(archidekt, "/admin").isValid());
    EXPECT_FALSE(ExternalDeckFetcher::redirectTarget(archidekt, "//evil.com/api/decks/1/").isValid());
    EXPECT_FALSE(ExternalDeckFetcher::redirectTarget(archidekt, "").isValid());

    const QUrl moxfield("https://api.moxfield.com/v2/decks/all/abc");
    EXPECT_TRUE(ExternalDeckFetcher::redirectTarget(moxfield, "/v2/decks/all/abd").isValid());
    EXPECT_FALSE(ExternalDeckFetcher::redirectTarget(moxfield, "https://moxfield.com/v2/decks/all/abc").isValid());
    EXPECT_FALSE(ExternalDeckFetcher::redirectTarget(moxfield, "/login").isValid());
}

TEST(ExternalDeckParse, ArchidektCommandersSideboardAndExclusions)
{
    const auto deck = ExternalDeckFetcher::parseArchidekt(fixture("archidekt_commander.json"));
    ASSERT_TRUE(deck);
    EXPECT_EQ(deck->name, "Partners in Crime");
    EXPECT_EQ(deck->updatedAt, "2026-11-30T12:34:56.000000Z");
    EXPECT_EQ(deck->commanders,
              (QStringList{"Thrasios, Triton Hero", "Tymna the Weaver", "Missing Printing Line Break"}));
    EXPECT_EQ(deck->decklist, "Commander\n"
                              "1 Thrasios, Triton Hero (CM2) 27\n"
                              "1 Tymna the Weaver (CM2) 28\n"
                              "1 Missing Printing Line Break\n"
                              "\n"
                              "Deck\n"
                              "1 Sol Ring (C21) 255\n"
                              "10 Forest (BFZ) 280\n"
                              "\n"
                              "Sideboard\n"
                              "1 Lurrus of the Dream-Den (IKO) 9\n"
                              "1 Kaheera, the Orphanguard (IKO) 1\n");
    EXPECT_FALSE(deck->decklist.contains("Ragavan"));
    EXPECT_FALSE(deck->decklist.contains("Solitude"));
    EXPECT_FALSE(deck->decklist.contains("Not Counted Either"));
}

TEST(ExternalDeckParse, MoxfieldBoardsCompanionAndMaybeboard)
{
    const auto deck = ExternalDeckFetcher::parseMoxfield(fixture("moxfield_commander.json"));
    ASSERT_TRUE(deck);
    EXPECT_EQ(deck->name, "Atraxa Superfriends");
    EXPECT_EQ(deck->updatedAt, "2026-12-01T08:00:00.000Z");
    EXPECT_EQ(deck->commanders, QStringList{"Atraxa, Praetors' Voice"});
    EXPECT_EQ(deck->decklist, "Commander\n"
                              "1 Atraxa, Praetors' Voice (C16) 28\n"
                              "\n"
                              "Deck\n"
                              "1 Arcane Signet (CMM) 400\n"
                              "12 Island (UNF) 235\n"
                              "1 No Printing\n"
                              "1 Sol Ring (C21) 263\n"
                              "\n"
                              "Sideboard\n"
                              "1 Pithing Needle (IMA) 222\n"
                              "1 Lurrus of the Dream-Den (IKO) 226\n");
    EXPECT_FALSE(deck->decklist.contains("Rhystic"));
}

TEST(ExternalDeckParse, MoxfieldPartners)
{
    const auto deck = ExternalDeckFetcher::parseMoxfield(fixture("moxfield_partners.json"));
    ASSERT_TRUE(deck);
    EXPECT_EQ(deck->commanders, (QStringList{"Thrasios, Triton Hero", "Tymna the Weaver"}));
}

TEST(ExternalDeckParse, RejectsGarbageAndEmpty)
{
    EXPECT_FALSE(ExternalDeckFetcher::parseArchidekt("not json"));
    EXPECT_FALSE(ExternalDeckFetcher::parseArchidekt("[]"));
    EXPECT_FALSE(ExternalDeckFetcher::parseArchidekt(R"({"name":"x","cards":[]})"));
    EXPECT_FALSE(ExternalDeckFetcher::parseMoxfield("<html>"));
    EXPECT_FALSE(ExternalDeckFetcher::parseMoxfield(R"({"name":"x"})"));
    EXPECT_FALSE(ExternalDeckFetcher::parseMoxfield(R"({"name":"x","mainboard":{}})"));
    EXPECT_FALSE(ExternalDeckFetcher::parseMoxfield(R"({"mainboard":{"a":{"quantity":0,"card":{"name":"Sol Ring"}}}})"));
}

TEST(ExternalDeckStatus, MapsHttpAnswers)
{
    const auto arch = refFor("archidekt");
    const auto mox = refFor("moxfield");
    EXPECT_EQ(ExternalDeckFetcher::mapReply(arch, http(200, fixture("archidekt_commander.json"))).status, Status::Ok);
    EXPECT_EQ(ExternalDeckFetcher::mapReply(mox, http(200, fixture("moxfield_commander.json"))).status, Status::Ok);
    EXPECT_EQ(ExternalDeckFetcher::mapReply(mox, http(401)).status, Status::Blocked);
    EXPECT_EQ(ExternalDeckFetcher::mapReply(mox, http(403, fixture("cloudflare_challenge.html"), "text/html")).status,
              Status::Blocked);
    EXPECT_EQ(ExternalDeckFetcher::mapReply(mox, http(200, fixture("cloudflare_challenge.html"), "text/html")).status,
              Status::Blocked);
    // An HTML body without an HTML content type is still a challenge page.
    EXPECT_EQ(ExternalDeckFetcher::mapReply(mox, http(200, fixture("cloudflare_challenge.html"))).status,
              Status::Blocked);
    EXPECT_EQ(ExternalDeckFetcher::mapReply(mox, http(503, fixture("cloudflare_challenge.html"), "text/html")).status,
              Status::Blocked);
    EXPECT_EQ(ExternalDeckFetcher::mapReply(arch, http(404)).status, Status::NotFound);
    EXPECT_EQ(ExternalDeckFetcher::mapReply(arch, http(500)).status, Status::Failed);
    EXPECT_EQ(ExternalDeckFetcher::mapReply(arch, http(0)).status, Status::Failed);
    EXPECT_EQ(ExternalDeckFetcher::mapReply(arch, http(200, "{}")).status, Status::Failed);
    EXPECT_EQ(ExternalDeckFetcher::mapReply(arch, http(302)).status, Status::Failed);

    auto big = http(200, fixture("archidekt_commander.json"));
    big.tooLarge = true;
    EXPECT_EQ(ExternalDeckFetcher::mapReply(arch, big).status, Status::Failed);

    auto challenge429 = http(429, "<html>challenge</html>", "text/html");
    EXPECT_EQ(ExternalDeckFetcher::mapReply(mox, challenge429).status, Status::Blocked);
    auto flagged429 = http(429);
    flagged429.challenge = true;
    EXPECT_EQ(ExternalDeckFetcher::mapReply(mox, flagged429).status, Status::Blocked);
    auto plain429 = http(429, R"({"error":"slow down"})");
    plain429.retryAfterSeconds = 120;
    const auto limited = ExternalDeckFetcher::mapReply(arch, plain429);
    EXPECT_EQ(limited.status, Status::RateLimited);
    EXPECT_EQ(limited.retryAfterSeconds, 120);
    EXPECT_EQ(ExternalDeckFetcher::mapReply(arch, http(429)).retryAfterSeconds, 60);
}

TEST(ExternalDeckFetch, UnsupportedUrlNeverReachesTheNetwork)
{
    FakeSite site;
    ExternalDeckFetcher fetcher({}, site.transport());
    const auto outcome = fetch(fetcher, "alice", "https://evil.com/decks/1");
    EXPECT_EQ(outcome.status, Status::UnsupportedUrl);
    EXPECT_TRUE(site.urls.isEmpty());
}

TEST(ExternalDeckFetch, FetchesBuiltUrlAndCaches)
{
    FakeSite site;
    site.answers.append(http(200, fixture("moxfield_commander.json")));
    ExternalDeckFetcher fetcher({}, site.transport());
    const auto first = fetch(fetcher, "alice", "https://moxfield.com/decks/abc");
    ASSERT_EQ(first.status, Status::Ok);
    EXPECT_EQ(first.provider, "moxfield");
    EXPECT_EQ(first.deck.commanders, QStringList{"Atraxa, Praetors' Voice"});
    ASSERT_EQ(site.urls.size(), 1);
    EXPECT_EQ(site.urls[0].toString(), "https://api.moxfield.com/v2/decks/all/abc");

    // A second user hits the cache, not the site.
    const auto second = fetch(fetcher, "bob", "moxfield.com/decks/abc");
    EXPECT_EQ(second.status, Status::Ok);
    EXPECT_EQ(site.urls.size(), 1);
}

TEST(ExternalDeckFetch, FailuresAreNotCached)
{
    FakeSite site;
    site.answers = {http(403), http(200, fixture("archidekt_commander.json"))};
    ExternalDeckFetcher fetcher({}, site.transport());
    EXPECT_EQ(fetch(fetcher, "alice", "archidekt.com/decks/1").status, Status::Blocked);
    EXPECT_EQ(fetch(fetcher, "alice", "archidekt.com/decks/1").status, Status::Ok);
    EXPECT_EQ(site.urls.size(), 2);
}

TEST(ExternalDeckFetch, FollowsSameHostRedirectOnlyAndNeverOffHost)
{
    FakeSite site;
    auto redirect = http(301);
    redirect.location = "/api/decks/1";
    site.answers = {redirect, http(200, fixture("archidekt_commander.json"))};
    ExternalDeckFetcher fetcher({}, site.transport());
    EXPECT_EQ(fetch(fetcher, "alice", "archidekt.com/decks/1").status, Status::Ok);
    EXPECT_EQ(site.urls.size(), 2);

    FakeSite evil;
    auto away = http(302);
    away.location = "https://evil.com/steal";
    evil.answers = {away, http(200, fixture("archidekt_commander.json"))};
    ExternalDeckFetcher second({}, evil.transport());
    EXPECT_EQ(fetch(second, "alice", "archidekt.com/decks/2").status, Status::Failed);
    EXPECT_EQ(evil.urls.size(), 1);

    FakeSite loop;
    auto again = http(302);
    again.location = "/api/decks/3";
    loop.answers = {again, again, again, again};
    ExternalDeckFetcher third({}, loop.transport());
    EXPECT_EQ(fetch(third, "alice", "archidekt.com/decks/3").status, Status::Failed);
    EXPECT_LE(loop.urls.size(), 3);
}

TEST(ExternalDeckFetch, PerAccountRateLimit)
{
    FakeSite site;
    ExternalDeckConfig config;
    config.maxPerHour = 3;
    ExternalDeckFetcher fetcher(config, site.transport());
    const qint64 t0 = 1000000;
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(fetcher.checkLimit("Alice", t0 + i).status, Status::Ok);
    }
    const auto blocked = fetcher.checkLimit("alice", t0 + 10);
    EXPECT_EQ(blocked.status, Status::RateLimited);
    EXPECT_EQ(blocked.retryAfterSeconds, 3600 - 10);
    // Other accounts are independent; the window ages out.
    EXPECT_EQ(fetcher.checkLimit("bob", t0 + 10).status, Status::Ok);
    EXPECT_EQ(fetcher.checkLimit("alice", t0 + 3600).status, Status::Ok);
}

TEST(ExternalDeckFetch, RateLimitAppliesToSubmitButNotCacheHits)
{
    FakeSite site;
    for (int i = 0; i < 5; ++i) {
        site.answers.append(http(200, fixture("archidekt_commander.json")));
    }
    ExternalDeckConfig config;
    config.maxPerHour = 2;
    ExternalDeckFetcher fetcher(config, site.transport());
    EXPECT_EQ(fetch(fetcher, "alice", "archidekt.com/decks/1").status, Status::Ok);
    EXPECT_EQ(fetch(fetcher, "alice", "archidekt.com/decks/1").status, Status::Ok); // cache, free
    EXPECT_EQ(fetch(fetcher, "alice", "archidekt.com/decks/2").status, Status::Ok);
    const auto limited = fetch(fetcher, "alice", "archidekt.com/decks/3");
    EXPECT_EQ(limited.status, Status::RateLimited);
    EXPECT_GT(limited.retryAfterSeconds, 0);
    EXPECT_EQ(limited.provider, "archidekt");
    EXPECT_EQ(site.urls.size(), 2);
}

TEST(ExternalDeckFetch, CacheExpiresAfterFiveMinutes)
{
    ExternalDeckFetcher fetcher({});
    ExternalDeck deck;
    deck.name = "x";
    fetcher.cachePut("moxfield:abc", deck, 1000);
    EXPECT_TRUE(fetcher.cacheGet("moxfield:abc", 1000 + 299));
    EXPECT_FALSE(fetcher.cacheGet("moxfield:abc", 1000 + 300));
    EXPECT_FALSE(fetcher.cacheGet("moxfield:abc", 1000 + 301));
    EXPECT_FALSE(fetcher.cacheGet("archidekt:abc", 1000));
}

TEST(ExternalDeckFetch, DisabledRefusesAfterUrlCheck)
{
    FakeSite site;
    ExternalDeckConfig config;
    config.enabled = false;
    ExternalDeckFetcher fetcher(config, site.transport());
    EXPECT_EQ(fetch(fetcher, "alice", "archidekt.com/decks/1").status, Status::Failed);
    EXPECT_TRUE(site.urls.isEmpty());
}

TEST(ExternalDeckConfig, DefaultsAreOnWithSaneLimits)
{
    const auto config = ExternalDeckConfig::fromSettings([](const QString &, const QVariant &fallback) { return fallback; });
    EXPECT_TRUE(config.enabled);
    EXPECT_EQ(config.maxPerHour, 20);
    EXPECT_EQ(config.cacheSeconds, 300);
    EXPECT_EQ(config.timeoutMs, 10000);
    EXPECT_EQ(config.maxResponseBytes, 2 * 1024 * 1024);
}
