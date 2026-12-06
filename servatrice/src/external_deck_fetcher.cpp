#include "external_deck_fetcher.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>
#include <QThread>
#include <algorithm>
#include <memory>

namespace
{
using Status = ExternalDeckOutcome::Status;

constexpr auto kArchidekt = "archidekt";
constexpr auto kMoxfield = "moxfield";
constexpr int kCacheMaxEntries = 64;

ExternalDeckOutcome outcomeOf(Status status, const QString &provider, const QString &message)
{
    ExternalDeckOutcome outcome;
    outcome.status = status;
    outcome.provider = provider;
    outcome.message = message;
    return outcome;
}

struct Line
{
    int quantity = 1;
    QString name;
    QString set;
    QString collector;
};

QString oneLine(QString text)
{
    text.replace(QLatin1Char('\r'), QLatin1Char(' '));
    text.replace(QLatin1Char('\n'), QLatin1Char(' '));
    return text.simplified();
}

QString formatLine(const Line &line)
{
    QString text = QStringLiteral("%1 %2").arg(line.quantity).arg(line.name);
    if (!line.set.isEmpty()) {
        text += QStringLiteral(" (%1)").arg(line.set.toUpper());
        if (!line.collector.isEmpty()) {
            text += QLatin1Char(' ') + line.collector;
        }
    }
    return text;
}

struct Sections
{
    QList<Line> commanders;
    QList<Line> deck;
    QList<Line> sideboard;

    void add(QList<Line> &target, Line line)
    {
        line.name = oneLine(line.name);
        line.set = oneLine(line.set);
        line.collector = oneLine(line.collector);
        if (line.name.isEmpty() || line.quantity <= 0) {
            return;
        }
        target.append(line);
    }

    [[nodiscard]] std::optional<ExternalDeck> build(const QString &name, const QString &updatedAt) const
    {
        if (commanders.isEmpty() && deck.isEmpty() && sideboard.isEmpty()) {
            return std::nullopt;
        }
        ExternalDeck result;
        result.name = oneLine(name);
        result.updatedAt = updatedAt;
        QStringList out;
        auto addSection = [&out](const QString &heading, const QList<Line> &lines) {
            if (lines.isEmpty()) {
                return;
            }
            if (!out.isEmpty()) {
                out.append(QString());
            }
            out.append(heading);
            for (const Line &line : lines) {
                out.append(formatLine(line));
            }
        };
        addSection(QStringLiteral("Commander"), commanders);
        addSection(QStringLiteral("Deck"), deck);
        addSection(QStringLiteral("Sideboard"), sideboard);
        result.decklist = out.join(QLatin1Char('\n')) + QLatin1Char('\n');
        for (const Line &line : commanders) {
            if (!result.commanders.contains(line.name)) {
                result.commanders.append(line.name);
            }
        }
        return result;
    }
};

QString collectorOf(const QJsonValue &value)
{
    if (value.isString()) {
        return value.toString();
    }
    if (value.isDouble()) {
        return QString::number(value.toInt());
    }
    return {};
}

bool looksLikeHtml(const QByteArray &body, const QString &contentType)
{
    if (contentType.contains(QLatin1String("html"), Qt::CaseInsensitive)) {
        return true;
    }
    for (const char c : body.left(64)) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        return c == '<';
    }
    return false;
}

void parseMoxfieldBoard(const QJsonValue &board, QList<Line> &target, Sections &sections)
{
    const QJsonObject cards = board.toObject();
    for (auto it = cards.begin(); it != cards.end(); ++it) {
        const QJsonObject entry = it.value().toObject();
        const QJsonObject card = entry.value(QStringLiteral("card")).toObject();
        Line line;
        line.quantity = entry.value(QStringLiteral("quantity")).toInt(1);
        line.name = card.value(QStringLiteral("name")).toString();
        line.set = card.value(QStringLiteral("set")).toString();
        line.collector = collectorOf(card.value(QStringLiteral("cn")));
        sections.add(target, line);
    }
    // Hash order is not stable; keep output deterministic.
    std::stable_sort(target.begin(), target.end(), [](const Line &a, const Line &b) { return a.name < b.name; });
}
} // namespace

ExternalDeckConfig ExternalDeckConfig::fromSettings(const Getter &get)
{
    ExternalDeckConfig config;
    config.enabled = get(QStringLiteral("deckfetch/enabled"), true).toBool();
    config.maxPerHour = qMax(0, get(QStringLiteral("deckfetch/max_per_hour"), 20).toInt());
    config.cacheSeconds = qBound(0, get(QStringLiteral("deckfetch/cache_seconds"), 300).toInt(), 86400);
    config.timeoutMs = qBound(1000, get(QStringLiteral("deckfetch/timeout_ms"), 10000).toInt(), 60000);
    return config;
}

ExternalDeckFetcher::ExternalDeckFetcher(ExternalDeckConfig config, Transport customTransport, QObject *parent)
    : QObject(parent), cfg(std::move(config)), transport(std::move(customTransport))
{
}

std::optional<ExternalDeckRef> ExternalDeckFetcher::parseUrl(const QString &input)
{
    const QString url = input.trimmed();
    if (url.isEmpty() || url.size() > 300) {
        return std::nullopt;
    }
    for (const QChar c : url) {
        if (c.isSpace() || c.unicode() < 0x20 || c.unicode() > 0x7e) {
            return std::nullopt;
        }
    }
    // The host must be followed directly by /decks/: nothing between them (no userinfo, port or extra labels).
    static const QRegularExpression archidekt(
        QStringLiteral("^(?:https?://)?(?:www\\.)?archidekt\\.com/decks/([0-9]{1,12})(?:[/?#].*)?$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression moxfield(
        QStringLiteral("^(?:https?://)?(?:www\\.)?moxfield\\.com/decks/([A-Za-z0-9_-]{1,40})(?:[/?#].*)?$"),
        QRegularExpression::CaseInsensitiveOption);

    if (const auto match = archidekt.match(url); match.hasMatch()) {
        ExternalDeckRef ref;
        ref.provider = QLatin1String(kArchidekt);
        ref.id = match.captured(1);
        ref.apiUrl = QUrl(QStringLiteral("https://archidekt.com/api/decks/%1/").arg(ref.id));
        return ref;
    }
    if (const auto match = moxfield.match(url); match.hasMatch()) {
        ExternalDeckRef ref;
        ref.provider = QLatin1String(kMoxfield);
        ref.id = match.captured(1);
        ref.apiUrl = QUrl(QStringLiteral("https://api.moxfield.com/v2/decks/all/%1").arg(ref.id));
        return ref;
    }
    return std::nullopt;
}

QUrl ExternalDeckFetcher::redirectTarget(const QUrl &from, const QString &location)
{
    if (location.isEmpty() || location.size() > 500) {
        return {};
    }
    const QUrl target = from.resolved(QUrl(location));
    if (!target.isValid() || target.scheme() != QLatin1String("https") || target.host() != from.host() ||
        target.port() != -1 || !target.userInfo().isEmpty()) {
        return {};
    }
    // Same host, same API prefix: never a different path family.
    const QString prefix = from.host() == QLatin1String("archidekt.com") ? QStringLiteral("/api/decks/")
                                                                          : QStringLiteral("/v2/decks/all/");
    if (!target.path().startsWith(prefix)) {
        return {};
    }
    return target;
}

std::optional<ExternalDeck> ExternalDeckFetcher::parseArchidekt(const QByteArray &json)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        return std::nullopt;
    }
    const QJsonObject root = doc.object();
    if (!root.value(QStringLiteral("cards")).isArray()) {
        return std::nullopt;
    }

    // Deck-level categories say which ones are left out of the deck (maybeboard-style, includedInDeck=false).
    QSet<QString> excluded;
    QSet<QString> sideboardNames{QStringLiteral("sideboard"), QStringLiteral("companion")};
    QSet<QString> maybeNames{QStringLiteral("maybeboard")};
    for (const QJsonValue &value : root.value(QStringLiteral("categories")).toArray()) {
        const QJsonObject category = value.toObject();
        const QString name = category.value(QStringLiteral("name")).toString().toLower();
        if (category.contains(QStringLiteral("includedInDeck")) &&
            !category.value(QStringLiteral("includedInDeck")).toBool(true)) {
            excluded.insert(name);
        }
    }

    Sections sections;
    for (const QJsonValue &value : root.value(QStringLiteral("cards")).toArray()) {
        const QJsonObject entry = value.toObject();
        const QJsonObject card = entry.value(QStringLiteral("card")).toObject();
        Line line;
        line.quantity = entry.value(QStringLiteral("quantity")).toInt(1);
        line.name = card.value(QStringLiteral("oracleCard")).toObject().value(QStringLiteral("name")).toString();
        if (line.name.isEmpty()) {
            line.name = card.value(QStringLiteral("name")).toString();
        }
        line.set = card.value(QStringLiteral("edition")).toObject().value(QStringLiteral("editioncode")).toString();
        line.collector = collectorOf(card.value(QStringLiteral("collectorNumber")));

        bool commander = false;
        bool skip = false;
        bool side = false;
        for (const QJsonValue &categoryValue : entry.value(QStringLiteral("categories")).toArray()) {
            const QString category = categoryValue.toString().toLower();
            if (category == QLatin1String("commander")) {
                commander = true;
            } else if (maybeNames.contains(category) || excluded.contains(category)) {
                skip = true;
            } else if (sideboardNames.contains(category)) {
                side = true;
            }
        }
        if (commander) {
            sections.add(sections.commanders, line);
        } else if (skip) {
            continue;
        } else if (side) {
            sections.add(sections.sideboard, line);
        } else {
            sections.add(sections.deck, line);
        }
    }
    return sections.build(root.value(QStringLiteral("name")).toString(),
                          root.value(QStringLiteral("updatedAt")).toString());
}

std::optional<ExternalDeck> ExternalDeckFetcher::parseMoxfield(const QByteArray &json)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        return std::nullopt;
    }
    const QJsonObject root = doc.object();
    if (!root.contains(QStringLiteral("mainboard")) && !root.contains(QStringLiteral("commanders"))) {
        return std::nullopt;
    }
    Sections sections;
    parseMoxfieldBoard(root.value(QStringLiteral("commanders")), sections.commanders, sections);
    parseMoxfieldBoard(root.value(QStringLiteral("mainboard")), sections.deck, sections);
    parseMoxfieldBoard(root.value(QStringLiteral("sideboard")), sections.sideboard, sections);
    // The companion sits in the sideboard section so importers treat it as outside the 100.
    QList<Line> companions;
    parseMoxfieldBoard(root.value(QStringLiteral("companions")), companions, sections);
    sections.sideboard.append(companions);
    return sections.build(root.value(QStringLiteral("name")).toString(),
                          root.value(QStringLiteral("lastUpdatedAtUtc")).toString());
}

ExternalDeckOutcome ExternalDeckFetcher::mapReply(const ExternalDeckRef &ref, const HttpReply &reply)
{
    const QString &p = ref.provider;
    const bool html = looksLikeHtml(reply.body, reply.contentType);
    if (reply.tooLarge) {
        return outcomeOf(Status::Failed, p, QStringLiteral("The deck page was too large to read."));
    }
    if (reply.status <= 0) {
        return outcomeOf(Status::Failed, p, QStringLiteral("Could not reach the deck site."));
    }
    if (reply.status == 401 || reply.status == 403) {
        return outcomeOf(Status::Blocked, p,
                         QStringLiteral("The deck site refused the server. Paste the decklist instead."));
    }
    if (reply.status == 404 || reply.status == 410) {
        return outcomeOf(Status::NotFound, p, QStringLiteral("That deck was not found or is private."));
    }
    if (reply.status == 429) {
        if (reply.challenge || html) {
            return outcomeOf(Status::Blocked, p,
                             QStringLiteral("The deck site refused the server. Paste the decklist instead."));
        }
        ExternalDeckOutcome outcome =
            outcomeOf(Status::RateLimited, p, QStringLiteral("The deck site is throttling requests. Try again later."));
        outcome.retryAfterSeconds = reply.retryAfterSeconds > 0 ? qMin(reply.retryAfterSeconds, 3600) : 60;
        return outcome;
    }
    if (reply.status == 200) {
        if (html || reply.challenge) {
            return outcomeOf(Status::Blocked, p,
                             QStringLiteral("The deck site answered with a web page, not a deck. Paste the decklist instead."));
        }
        const auto deck = p == QLatin1String(kArchidekt) ? parseArchidekt(reply.body) : parseMoxfield(reply.body);
        if (!deck) {
            return outcomeOf(Status::Failed, p, QStringLiteral("The deck was empty or could not be read."));
        }
        ExternalDeckOutcome outcome;
        outcome.status = Status::Ok;
        outcome.provider = p;
        outcome.deck = *deck;
        return outcome;
    }
    if (reply.challenge || (reply.status >= 500 && html)) {
        return outcomeOf(Status::Blocked, p,
                         QStringLiteral("The deck site refused the server. Paste the decklist instead."));
    }
    return outcomeOf(Status::Failed, p, QStringLiteral("The deck site answered with HTTP %1.").arg(reply.status));
}

std::optional<ExternalDeck> ExternalDeckFetcher::cacheGet(const QString &key, qint64 nowSeconds)
{
    QMutexLocker lock(&cacheMutex);
    const auto it = cache.constFind(key);
    if (it == cache.constEnd()) {
        return std::nullopt;
    }
    if (nowSeconds - it->storedAt >= cfg.cacheSeconds || nowSeconds < it->storedAt) {
        cache.remove(key);
        return std::nullopt;
    }
    return it->deck;
}

void ExternalDeckFetcher::cachePut(const QString &key, const ExternalDeck &deck, qint64 nowSeconds)
{
    if (cfg.cacheSeconds <= 0) {
        return;
    }
    QMutexLocker lock(&cacheMutex);
    if (cache.size() >= kCacheMaxEntries) {
        for (auto it = cache.begin(); it != cache.end();) {
            it = (nowSeconds - it->storedAt >= cfg.cacheSeconds) ? cache.erase(it) : std::next(it);
        }
        while (cache.size() >= kCacheMaxEntries) {
            cache.erase(cache.begin());
        }
    }
    cache.insert(key, CacheEntry{deck, nowSeconds});
}

ExternalDeckOutcome ExternalDeckFetcher::checkLimit(const QString &userName, qint64 nowSeconds)
{
    const QString key = QStringLiteral("deckfetch:") + userName.toLower();
    if (limiter.recordAttemptAt(key, cfg.maxPerHour, 3600, nowSeconds)) {
        ExternalDeckOutcome outcome =
            outcomeOf(Status::RateLimited, {}, QStringLiteral("You have fetched too many decks recently. Try again later."));
        outcome.retryAfterSeconds = limiter.retryAfterSecondsAt(key, cfg.maxPerHour, 3600, nowSeconds);
        return outcome;
    }
    ExternalDeckOutcome ok;
    ok.status = Status::Ok;
    return ok;
}

void ExternalDeckFetcher::submit(const QString &userName, const QString &url, Done done)
{
    const auto ref = parseUrl(url);
    if (!ref) {
        done(outcomeOf(Status::UnsupportedUrl, {},
                       QStringLiteral("Only archidekt.com/decks/<id> and moxfield.com/decks/<id> links are supported.")));
        return;
    }
    if (!cfg.enabled) {
        done(outcomeOf(Status::Failed, ref->provider, QStringLiteral("Fetching decks by link is turned off on this server.")));
        return;
    }
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (const auto cached = cacheGet(ref->cacheKey(), now)) {
        ExternalDeckOutcome outcome;
        outcome.status = Status::Ok;
        outcome.provider = ref->provider;
        outcome.deck = *cached;
        done(outcome);
        return;
    }
    ExternalDeckOutcome limited = checkLimit(userName, now);
    if (limited.status != Status::Ok) {
        limited.provider = ref->provider;
        done(limited);
        return;
    }
    if (QThread::currentThread() == thread()) {
        send(*ref, ref->apiUrl, cfg.maxRedirects, std::move(done));
    } else {
        const ExternalDeckRef copy = *ref;
        QMetaObject::invokeMethod(
            this,
            [this, copy, done = std::move(done)]() mutable { send(copy, copy.apiUrl, cfg.maxRedirects, std::move(done)); },
            Qt::QueuedConnection);
    }
}

void ExternalDeckFetcher::send(const ExternalDeckRef &ref, QUrl url, int redirectsLeft, Done done)
{
    auto reply = [this, ref, url, redirectsLeft, done = std::move(done)](const HttpReply &answer) mutable {
        if (answer.status >= 300 && answer.status < 400) {
            const QUrl next = redirectTarget(url, answer.location);
            if (next.isValid() && redirectsLeft > 0) {
                send(ref, next, redirectsLeft - 1, std::move(done));
            } else {
                done(outcomeOf(Status::Failed, ref.provider, QStringLiteral("The deck site redirected somewhere unexpected.")));
            }
            return;
        }
        ExternalDeckOutcome outcome = mapReply(ref, answer);
        if (outcome.status == Status::Ok) {
            cachePut(ref.cacheKey(), outcome.deck, QDateTime::currentSecsSinceEpoch());
        }
        done(outcome);
    };
    if (transport) {
        transport(url, std::move(reply));
    } else {
        sendWithNetwork(url, std::move(reply));
    }
}

void ExternalDeckFetcher::sendWithNetwork(const QUrl &url, Reply reply)
{
    if (!manager) {
        manager = new QNetworkAccessManager(this);
    }
    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/json");
    request.setRawHeader("User-Agent", "Cockatrice-Commander-Server deck-import");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(cfg.timeoutMs);

    QNetworkReply *networkReply = manager->get(request);
    auto tooLarge = std::make_shared<bool>(false);
    const qint64 cap = cfg.maxResponseBytes;
    connect(networkReply, &QNetworkReply::downloadProgress, networkReply, [networkReply, cap, tooLarge](qint64 received, qint64 total) {
        if ((received > cap || total > cap) && !*tooLarge) {
            *tooLarge = true;
            networkReply->abort();
        }
    });
    connect(networkReply, &QNetworkReply::finished, networkReply,
            [networkReply, cap, tooLarge, reply = std::move(reply)]() {
                HttpReply answer;
                answer.status = networkReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                answer.body = networkReply->read(cap + 1);
                answer.tooLarge = *tooLarge || answer.body.size() > cap;
                answer.contentType = QString::fromLatin1(networkReply->rawHeader("Content-Type"));
                answer.location = QString::fromLatin1(networkReply->rawHeader("Location"));
                answer.challenge = !networkReply->rawHeader("cf-mitigated").isEmpty();
                answer.retryAfterSeconds = networkReply->rawHeader("Retry-After").toInt();
                networkReply->deleteLater();
                reply(answer);
            });
}
