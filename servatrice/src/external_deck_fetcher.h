#ifndef EXTERNAL_DECK_FETCHER_H
#define EXTERNAL_DECK_FETCHER_H

#include "ratelimiter.h"

#include <QByteArray>
#include <QHash>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariant>
#include <functional>
#include <optional>

class QNetworkAccessManager;

/// Built-in limits; the feature is on by default. deckfetch/* settings only override them.
struct ExternalDeckConfig
{
    bool enabled = true;
    int maxPerHour = 20; ///< per account, network fetches only (cache hits are free); 0 disables the limit
    int cacheSeconds = 300;
    int timeoutMs = 10000;
    int maxResponseBytes = 2 * 1024 * 1024;
    int maxRedirects = 2;

    using Getter = std::function<QVariant(const QString &key, const QVariant &defaultValue)>;
    static ExternalDeckConfig fromSettings(const Getter &get);
};

/// A recognized deck link. The fetch URL is built here from the id only; nothing user-supplied is a host or path.
struct ExternalDeckRef
{
    QString provider; ///< "archidekt" or "moxfield"
    QString id;
    QUrl apiUrl;

    [[nodiscard]] QString cacheKey() const
    {
        return provider + QLatin1Char(':') + id;
    }
};

/// A parsed deck, already formatted for the client.
struct ExternalDeck
{
    QString name;
    QString decklist;
    QStringList commanders;
    QString updatedAt;
};

struct ExternalDeckOutcome
{
    enum class Status
    {
        Ok,
        UnsupportedUrl,
        Blocked,
        NotFound,
        RateLimited,
        Failed
    };
    Status status = Status::Failed;
    QString provider;
    ExternalDeck deck;
    QString message;
    int retryAfterSeconds = 0;
};

/**
 * @brief Fetches public Archidekt/Moxfield decks on behalf of logged-in players.
 *
 * submit() is thread safe: URL check, cache and rate limit run on the calling thread, the HTTP call runs in the
 * fetcher's own thread through the transport.
 */
class ExternalDeckFetcher : public QObject
{
    Q_OBJECT
public:
    struct HttpReply
    {
        int status = 0; ///< 0: no answer (network error, timeout, too large)
        QByteArray body;
        QString contentType;
        QString location; ///< Location header of a 3xx answer
        bool tooLarge = false;
        bool challenge = false; ///< a Cloudflare challenge header (cf-mitigated) was present
        int retryAfterSeconds = 0;
    };
    using Reply = std::function<void(const HttpReply &reply)>;
    /// Sends one GET to @p url (no redirect following) and calls @p reply once.
    using Transport = std::function<void(const QUrl &url, Reply reply)>;
    using Done = std::function<void(const ExternalDeckOutcome &)>;

    explicit ExternalDeckFetcher(ExternalDeckConfig config, Transport transport = {}, QObject *parent = nullptr);

    [[nodiscard]] const ExternalDeckConfig &config() const
    {
        return cfg;
    }

    /// @p done runs exactly once, possibly before submit() returns (refusal, cache hit) and possibly on another thread.
    void submit(const QString &userName, const QString &url, Done done);

    /// URL allowlist. Empty on anything but the two exact shapes.
    static std::optional<ExternalDeckRef> parseUrl(const QString &url);
    /// The Location of a redirect if it stays on the same provider host over https, else an invalid URL.
    static QUrl redirectTarget(const QUrl &from, const QString &location);
    /// Maps an HTTP answer to an outcome, parsing the body for 200.
    static ExternalDeckOutcome mapReply(const ExternalDeckRef &ref, const HttpReply &reply);
    static std::optional<ExternalDeck> parseArchidekt(const QByteArray &json);
    static std::optional<ExternalDeck> parseMoxfield(const QByteArray &json);

    /// Cache and limit steps, exposed for tests with an explicit clock.
    std::optional<ExternalDeck> cacheGet(const QString &key, qint64 nowSeconds);
    void cachePut(const QString &key, const ExternalDeck &deck, qint64 nowSeconds);
    ExternalDeckOutcome checkLimit(const QString &userName, qint64 nowSeconds);

private:
    void send(const ExternalDeckRef &ref, QUrl url, int redirectsLeft, Done done);
    void sendWithNetwork(const QUrl &url, Reply reply);

    struct CacheEntry
    {
        ExternalDeck deck;
        qint64 storedAt = 0;
    };

    ExternalDeckConfig cfg;
    Transport transport;
    RateLimiter limiter;
    QMutex cacheMutex;
    QHash<QString, CacheEntry> cache;
    QNetworkAccessManager *manager = nullptr;
};

#endif
