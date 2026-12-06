#ifndef PRIORITY_DECK_SUBMITTER_H
#define PRIORITY_DECK_SUBMITTER_H

#include "ratelimiter.h"

#include <QDateTime>
#include <QString>
#include <QVariant>
#include <functional>

/// The [priority_decks] section of servatrice.ini.
struct PriorityDeckConfig
{
    QString submissionsPath; ///< empty = feature off
    int maxPerDay = 5;       ///< per user; 0 disables the limit

    [[nodiscard]] bool isEnabled() const
    {
        return !submissionsPath.trimmed().isEmpty();
    }

    using Getter = std::function<QVariant(const QString &key, const QVariant &defaultValue)>;
    static PriorityDeckConfig fromSettings(const Getter &get);
};

struct PriorityDeckInput
{
    QString deckName;
    QString commander; ///< " + " separated
    QString url;
    QString notes;
    QString decklist; ///< `N Card Name` lines
    QString userName; ///< server username, recorded as `# submitted_by:`
};

struct PriorityDeckOutcome
{
    enum class Status
    {
        Ok,
        NotConfigured,
        RateLimited,
        Invalid,
        Failed
    };
    Status status = Status::Failed;
    QString message;
    int retryAfterSeconds = 0;
    int cardLines = 0;
    QString fileName; ///< set on Ok
};

/**
 * @brief Validates a priority deck and writes it in the docs/priority-decks format.
 *
 * Files land in the configured directory as `<slug>-<UTC timestamp>[-N].txt`, written to a `.tmp` file and renamed, so
 * the push script never sees a partial file. The per-user daily count lives in memory (a restart resets it). Notes go
 * in a single `# notes:` header, which deck_audit_driver ignores like any unknown header. Never writes a `# tier:`.
 */
class PriorityDeckSubmitter
{
public:
    static constexpr int maxDeckNameLength = 100;
    static constexpr int maxCommanderLength = 200;
    static constexpr int maxUrlLength = 300;
    static constexpr int maxNotesLength = 1000;
    static constexpr int maxCardNameLength = 100;
    static constexpr int maxCardLines = 250;
    static constexpr int maxCardCount = 99;
    static constexpr int daySeconds = 24 * 60 * 60;

    explicit PriorityDeckSubmitter(PriorityDeckConfig config);

    [[nodiscard]] const PriorityDeckConfig &config() const
    {
        return cfg;
    }

    /// @p now is injectable for tests (filename timestamp and rate window).
    PriorityDeckOutcome submit(const PriorityDeckInput &input, const QDateTime &now = QDateTime::currentDateTimeUtc());

    /// Removes control characters (newlines and tabs become spaces) and trims.
    static QString cleanLine(const QString &text);
    static QString slugify(const QString &text);

private:
    PriorityDeckConfig cfg;
    RateLimiter limiter;
};

#endif
