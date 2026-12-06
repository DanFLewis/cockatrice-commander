#ifndef SERVER_GAP_RECORDER_H
#define SERVER_GAP_RECORDER_H

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>

class Server_Game;

/**
 * GAP-LOG: a silent, structured record of every place the rules engine could not automate something because it
 * is not implemented. It is separate from the game chat and log: nothing here reaches a player. Each game keeps
 * one aggregate (deduplicated by code + card + ability, with a count) and hands it to a GapSink when the game
 * ends or the server shuts down. Records carry card names (data) and script text, never player names or ids.
 */
namespace gaplog
{

struct GapRecord
{
    QString code;        ///< reason code: `expr:Draw.NumCards`, `valid:unknown`, `refused:resolve`, ...
    QString card;        ///< card name (data)
    QString ability;     ///< the script line or ability involved: `A:1`, `T:0`, `SP`, or the script text
    QString api;         ///< the effect API (`Draw`, `ChangeZone`) when known
    QString detail;      ///< script text or the refusal wording, with the card name replaced by CARDNAME
    QString triggerMode; ///< the trigger mode (`ChangesZone`) when a trigger is involved
    QString site;        ///< which hook recorded it (`resolve`, `activate`, `trigger`, `mana`, `selector`, ...)
    int phase = -1;      ///< the game phase when first seen
    int count = 0;
};

/// What a sink receives for one game. @p automation is always true for a report that has records.
struct GapReport
{
    QString gameKey; ///< random per-game id, not the room's game id
    QDateTime started;
    QDateTime ended;
    bool automation = true;
    QString endReason; ///< `ended` or `shutdown`
    QList<GapRecord> gaps;
};

/// Where a finished game's aggregate goes. FileGapSink writes JSON; a queue sink can later submit the same
/// report as a new item kind (see the PR body).
class GapSink
{
public:
    virtual ~GapSink() = default;
    virtual void submit(const GapReport &report) = 0;
};

/// One JSON file per game in a directory, written to a temporary file and renamed into place.
class FileGapSink : public GapSink
{
public:
    explicit FileGapSink(const QString &directory) : dir(directory)
    {
    }
    void submit(const GapReport &report) override;
    /// The JSON text of @p report (one object, `gaps` is an array).
    static QByteArray toJson(const GapReport &report);

private:
    QString dir;
};

/// The per-game aggregate. Not thread-safe: used under the game's mutex.
class GapRecorder
{
public:
    /// Most distinct records one game keeps; a pathological script must not grow the aggregate without bound.
    static constexpr int MAX_DISTINCT = 2000;

    GapRecorder();
    void record(const GapRecord &gap);
    /// Total recordings so far (counts repeats); lets a caller see whether a nested hook already recorded.
    [[nodiscard]] int total() const
    {
        return recorded;
    }
    [[nodiscard]] bool empty() const
    {
        return records.isEmpty();
    }
    /// The aggregate so far, in first-seen order.
    [[nodiscard]] GapReport snapshot() const;
    /// Hands the aggregate to @p sink once and clears it. Does nothing when nothing was recorded.
    bool flush(GapSink *sink, const QString &reason);

private:
    QString key;
    QDateTime started;
    QList<GapRecord> records;
    QHash<QString, int> index;
    int recorded = 0;
};

/// The one entry every fallback site calls. Records nothing unless @p game automates card effects.
void recordGap(const Server_Game *game,
               const QString &code,
               const QString &card,
               const QString &ability = {},
               const QString &api = {},
               const QString &detail = {},
               const QString &site = {},
               const QString &triggerMode = {});

/// Records each reason of @p reasons (reason codes from checkSupport) as one gap.
void recordGaps(const Server_Game *game,
                const QStringList &reasons,
                const QString &card,
                const QString &ability,
                const QString &api,
                const QString &site);

/// Names the card and ability a command is working on, so gaps reported from rules code (which has no game in
/// reach) are attributed. Nest freely; the innermost scope wins.
class GapScope
{
public:
    GapScope(const Server_Game *game, const QString &card, const QString &ability = {}, const QString &api = {});
    ~GapScope();
    GapScope(const GapScope &) = delete;
    GapScope &operator=(const GapScope &) = delete;

private:
    struct Impl;
    Impl *impl;
};

} // namespace gaplog

#endif
