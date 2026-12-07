#ifndef SUBMISSION_STORE_SQL_H
#define SUBMISSION_STORE_SQL_H

#include "submission_store.h"

#include <QSqlDatabase>
#include <QStringList>
#include <atomic>
#include <functional>

/**
 * Submissions in the database table `<prefix>_submissions` (`cockatrice_submissions` with the default prefix).
 *
 * The schema version is NOT bumped (servatrice refuses to start on a mismatch and the owner cannot run migrations):
 * ensureSchema() runs `CREATE TABLE IF NOT EXISTS` at startup, and the same DDL ships as
 * docs/priority-decks/submissions.sql. If creating the table fails the store stays not ready and the queue answers
 * NOT_CONFIGURED.
 *
 * Qt connections belong to one thread, so the store asks a provider for the current thread's connection on every
 * call (see perThreadProvider()).
 */
class SqlSubmissionStore : public SubmissionStore
{
public:
    /// Returns an open connection usable on the calling thread, or an invalid one.
    using ConnectionProvider = std::function<QSqlDatabase()>;

    SqlSubmissionStore(ConnectionProvider provider, const QString &tablePrefix);

    /// A provider that lazily opens one named connection per thread with the given driver and credentials.
    static ConnectionProvider perThreadProvider(const QString &driver,
                                                const QString &host,
                                                const QString &database,
                                                const QString &user,
                                                const QString &password);

    /// Table name for a prefix; an unusable prefix (not [A-Za-z0-9_]+) falls back to "cockatrice".
    static QString tableName(const QString &prefix);
    /// DDL for the table: MySQL/MariaDB by default, SQLite for tests.
    static QStringList createStatements(const QString &table, bool sqlite = false);

    /// Creates the table if missing. Logs once and returns false on failure.
    bool ensureSchema();

    [[nodiscard]] bool isReady() const override
    {
        return ready;
    }
    bool insert(const SubmissionItem &item) override;
    QList<SubmissionItem> query(const SubmissionFilter &filter, int *total = nullptr) override;
    int pruneOldestPending(SubmissionKind kind, int keep) override;
    bool acknowledge(const QString &id, const QString &by, qint64 at) override;

    // The SQL strings, public so tests can pin them.
    [[nodiscard]] QString insertSql() const;
    [[nodiscard]] QString acknowledgeSql() const;
    [[nodiscard]] QString whereSql(const SubmissionFilter &filter) const;
    [[nodiscard]] QString selectSql(const SubmissionFilter &filter) const;
    [[nodiscard]] QString countSql(const SubmissionFilter &filter) const;

private:
    ConnectionProvider provider;
    QString table;
    std::atomic<bool> ready{false};
};

#endif
