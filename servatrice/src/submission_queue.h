#ifndef SUBMISSION_QUEUE_H
#define SUBMISSION_QUEUE_H

#include "ratelimiter.h"

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QMutex>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <functional>

/// The [submissions] section of servatrice.ini.
struct SubmissionsConfig
{
    QString queuePath;   ///< empty = feature off
    int maxPerDay = 5;   ///< per account and kind; 0 disables the limit

    [[nodiscard]] bool isEnabled() const
    {
        return !queuePath.trimmed().isEmpty();
    }

    using Getter = std::function<QVariant(const QString &key, const QVariant &defaultValue)>;
    /**
     * The queue is ON by default: when `submissions/queue_path` is not set, @p defaultPath is used. A key that is
     * present but empty turns the queue off.
     */
    static SubmissionsConfig fromSettings(const Getter &get, const QString &defaultPath);
};

enum class SubmissionKind
{
    PriorityDeck,
    IssueReport
};

struct PriorityDeckInput
{
    QString deckName;
    QString commander;  ///< " + " separated; used when the banner card is empty or not in the decklist
    QString bannerCard; ///< checked first
    QString url;
    QString notes;
    QString decklist; ///< `N Card Name` lines
    QString userName;
};

struct QueuedIssueInput
{
    QString title;
    QString body;
    int gameId = -1; ///< -1 = none
    QString clientVersion;
    QString userName;
};

struct SubmissionOutcome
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
    int cardLines = 0; ///< decks only, set on Ok
    QString itemId;    ///< set on Ok
};

/// One pending item as an admin sees it.
struct SubmissionItem
{
    QString id;
    SubmissionKind kind = SubmissionKind::PriorityDeck;
    qint64 created = 0; ///< epoch seconds
    QString submitter;
    QString payloadJson; ///< the full stored item, compact JSON
};

struct SubmissionList
{
    QList<SubmissionItem> items;
    int more = 0; ///< pending items beyond the limit
};

struct SubmissionAckResult
{
    int acked = 0;
    int ignored = 0;
};

/**
 * @brief The server's queue of player submissions (priority decks and issue reports).
 *
 * One JSON file per item, `<id>.json` in the queue directory, written to a `.tmp` file and renamed so a reader never
 * sees a partial file. Acknowledged items move to `handled/`. Nothing here touches the database, so no schema change
 * and no migration; an admin tool on another machine pulls items with list() and confirms them with acknowledge().
 * The per-account daily count lives in memory (a restart resets it), separately per kind.
 */
class SubmissionQueue
{
public:
    static constexpr int maxDeckNameLength = 100;
    static constexpr int maxCommanderLength = 200;
    static constexpr int maxUrlLength = 300;
    static constexpr int maxNotesLength = 1000;
    static constexpr int maxCardNameLength = 100;
    static constexpr int maxCardLines = 250;
    static constexpr int maxCardCount = 99;
    static constexpr int maxTitleLength = 120;
    static constexpr int maxBodyLength = 8000;
    static constexpr int maxListLimit = 500;
    static constexpr int daySeconds = 24 * 60 * 60;

    SubmissionQueue(SubmissionsConfig config, QString serverVersion);

    [[nodiscard]] const SubmissionsConfig &config() const
    {
        return cfg;
    }

    /// @p now is injectable for tests (ids, timestamps and the rate window).
    SubmissionOutcome submitDeck(const PriorityDeckInput &input,
                                 const QDateTime &now = QDateTime::currentDateTimeUtc());
    SubmissionOutcome submitIssue(const QueuedIssueInput &input,
                                  const QDateTime &now = QDateTime::currentDateTimeUtc());

    /// Pending items, oldest first. @p limit is clamped to 1..maxListLimit.
    SubmissionList list(int limit = maxListLimit) const;
    /// Moves each pending id to handled/. Unknown, malformed and already handled ids count as ignored.
    SubmissionAckResult acknowledge(const QStringList &ids);

    /// Removes control characters (newlines and tabs become spaces) and trims.
    static QString cleanLine(const QString &text);
    /// Like cleanLine but keeps line breaks (as \n) and tabs; for free-text bodies.
    static QString cleanText(const QString &text);
    static QString slugify(const QString &text);
    static bool isValidId(const QString &id);

private:
    SubmissionOutcome refuseIfOff() const;
    SubmissionOutcome rateLimited(const QString &limitKey, qint64 nowSecs, const QString &what) const;
    bool writeItem(const QString &id, const QJsonObject &item) const;
    QJsonObject baseItem(SubmissionKind kind, const QString &id, const QString &userName, const QDateTime &now) const;
    bool hasPendingDeckKey(const QString &deckKey) const;
    QString newId(SubmissionKind kind, const QDateTime &now) const;

    SubmissionsConfig cfg;
    QString serverVersion;
    RateLimiter limiter;
    mutable QMutex mutex; ///< serializes queue directory changes (duplicate check + write, ack)
};

#endif
