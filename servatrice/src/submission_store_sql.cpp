#include "submission_store_sql.h"

#include <QDebug>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>

namespace
{
const QString pendingText = QStringLiteral("pending");
const QString handledText = QStringLiteral("handled");
} // namespace

SqlSubmissionStore::SqlSubmissionStore(ConnectionProvider providerIn, const QString &tablePrefix)
    : provider(std::move(providerIn)), table(tableName(tablePrefix))
{
}

QString SqlSubmissionStore::tableName(const QString &prefix)
{
    static const QRegularExpression ok(QStringLiteral("^[A-Za-z0-9_]+$"));
    return (ok.match(prefix).hasMatch() ? prefix : QStringLiteral("cockatrice")) + QStringLiteral("_submissions");
}

QStringList SqlSubmissionStore::createStatements(const QString &table, bool sqlite)
{
    if (sqlite) {
        return {QStringLiteral("CREATE TABLE IF NOT EXISTS %1 ("
                               "id VARCHAR(100) NOT NULL PRIMARY KEY, "
                               "kind VARCHAR(20) NOT NULL, "
                               "created BIGINT NOT NULL, "
                               "submitter VARCHAR(255) NOT NULL DEFAULT '', "
                               "status VARCHAR(10) NOT NULL DEFAULT 'pending', "
                               "handled_by VARCHAR(255) NULL, "
                               "handled_at BIGINT NULL, "
                               "payload_json MEDIUMTEXT NOT NULL)")
                    .arg(table),
                QStringLiteral("CREATE INDEX IF NOT EXISTS %1_status_kind_created ON %1 (status, kind, created)")
                    .arg(table)};
    }
    return {QStringLiteral("CREATE TABLE IF NOT EXISTS %1 ("
                           "id VARCHAR(100) NOT NULL, "
                           "kind VARCHAR(20) NOT NULL, "
                           "created BIGINT NOT NULL, "
                           "submitter VARCHAR(255) NOT NULL DEFAULT '', "
                           "status VARCHAR(10) NOT NULL DEFAULT 'pending', "
                           "handled_by VARCHAR(255) NULL, "
                           "handled_at BIGINT NULL, "
                           "payload_json MEDIUMTEXT NOT NULL, "
                           "PRIMARY KEY (id), "
                           "KEY status_kind_created (status, kind, created)"
                           ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4")
                .arg(table)};
}

SqlSubmissionStore::ConnectionProvider SqlSubmissionStore::perThreadProvider(const QString &driver,
                                                                              const QString &host,
                                                                              const QString &database,
                                                                              const QString &user,
                                                                              const QString &password)
{
    return [=]() {
        const QString name =
            QStringLiteral("submissions_%1").arg(reinterpret_cast<quintptr>(QThread::currentThread()), 0, 16);
        QSqlDatabase db = QSqlDatabase::contains(name) ? QSqlDatabase::database(name, false)
                                                       : QSqlDatabase::addDatabase(driver, name);
        if (db.isOpen()) {
            QSqlQuery ping(db);
            if (ping.exec(QStringLiteral("SELECT 1"))) {
                return db;
            }
            db.close(); // stale connection: reopen below
        }
        db.setHostName(host);
        db.setDatabaseName(database);
        db.setUserName(user);
        db.setPassword(password);
        db.open();
        return db;
    };
}

bool SqlSubmissionStore::ensureSchema()
{
    QSqlDatabase db = provider();
    if (!db.isValid() || !db.isOpen()) {
        qWarning() << "Submissions: no database connection; submissions stay off";
        return false;
    }
    const bool sqlite = db.driverName() == QLatin1String("QSQLITE");
    for (const QString &statement : createStatements(table, sqlite)) {
        QSqlQuery query(db);
        if (!query.exec(statement)) {
            qWarning().noquote() << "Submissions: could not create table" << table << "-" << query.lastError().text()
                                 << "- submissions stay off. Create it with docs/priority-decks/submissions.sql.";
            return false;
        }
    }
    ready = true;
    return true;
}

QString SqlSubmissionStore::insertSql() const
{
    return QStringLiteral("INSERT INTO %1 (id, kind, created, submitter, status, payload_json) "
                          "VALUES (?, ?, ?, ?, 'pending', ?)")
        .arg(table);
}

QString SqlSubmissionStore::acknowledgeSql() const
{
    return QStringLiteral("UPDATE %1 SET status = 'handled', handled_by = ?, handled_at = ? "
                          "WHERE id = ? AND status = 'pending'")
        .arg(table);
}

QString SqlSubmissionStore::whereSql(const SubmissionFilter &filter) const
{
    QString where = QStringLiteral(" WHERE 1 = 1");
    if (filter.kind) {
        where += QStringLiteral(" AND kind = ?");
    }
    if (filter.status != SubmissionFilter::Status::Any) {
        where += QStringLiteral(" AND status = ?");
    }
    if (filter.since > 0) {
        where += QStringLiteral(" AND created >= ?");
    }
    if (filter.after) {
        where += QStringLiteral(" AND (created > ? OR (created = ? AND id > ?))");
    }
    return where;
}

QString SqlSubmissionStore::selectSql(const SubmissionFilter &filter) const
{
    return QStringLiteral("SELECT id, kind, created, submitter, status, handled_by, handled_at, payload_json FROM %1")
               .arg(table) +
           whereSql(filter) +
           QStringLiteral(" ORDER BY created ASC, id ASC LIMIT %1 OFFSET %2")
               .arg(qMax(0, filter.limit))
               .arg(qMax(0, filter.offset));
}

QString SqlSubmissionStore::countSql(const SubmissionFilter &filter) const
{
    return QStringLiteral("SELECT COUNT(*) FROM %1").arg(table) + whereSql(filter);
}

namespace
{
void bindFilter(QSqlQuery &query, const SubmissionFilter &filter)
{
    if (filter.kind) {
        query.addBindValue(submissionKindName(*filter.kind));
    }
    if (filter.status != SubmissionFilter::Status::Any) {
        query.addBindValue(filter.status == SubmissionFilter::Status::Pending ? pendingText : handledText);
    }
    if (filter.since > 0) {
        query.addBindValue(filter.since);
    }
    if (filter.after) {
        query.addBindValue(filter.after->created);
        query.addBindValue(filter.after->created);
        query.addBindValue(filter.after->id);
    }
}
} // namespace

bool SqlSubmissionStore::insert(const SubmissionItem &item)
{
    QSqlDatabase db = provider();
    if (!ready || !db.isOpen()) {
        return false;
    }
    QSqlQuery query(db);
    query.prepare(insertSql());
    query.addBindValue(item.id);
    query.addBindValue(submissionKindName(item.kind));
    query.addBindValue(item.created);
    query.addBindValue(item.submitter);
    query.addBindValue(item.payloadJson);
    if (!query.exec()) {
        qWarning().noquote() << "Submissions: insert failed:" << query.lastError().text();
        return false;
    }
    return true;
}

QList<SubmissionItem> SqlSubmissionStore::query(const SubmissionFilter &filter, int *total)
{
    QList<SubmissionItem> out;
    if (total) {
        *total = 0;
    }
    QSqlDatabase db = provider();
    if (!ready || !db.isOpen()) {
        return out;
    }
    if (total) {
        QSqlQuery count(db);
        count.prepare(countSql(filter));
        bindFilter(count, filter);
        if (count.exec() && count.next()) {
            *total = count.value(0).toInt();
        }
    }
    QSqlQuery query(db);
    query.prepare(selectSql(filter));
    bindFilter(query, filter);
    if (!query.exec()) {
        qWarning().noquote() << "Submissions: query failed:" << query.lastError().text();
        return out;
    }
    while (query.next()) {
        SubmissionItem item;
        item.id = query.value(0).toString();
        item.kind = submissionKindFromName(query.value(1).toString()).value_or(SubmissionKind::PriorityDeck);
        item.created = query.value(2).toLongLong();
        item.submitter = query.value(3).toString();
        item.handled = query.value(4).toString() == handledText;
        item.handledBy = query.value(5).toString();
        item.handledAt = query.value(6).toLongLong();
        item.payloadJson = query.value(7).toString();
        out.append(item);
    }
    return out;
}

int SqlSubmissionStore::pruneOldestPending(SubmissionKind kind, int keep)
{
    QSqlDatabase db = provider();
    if (!ready || !db.isOpen()) {
        return 0;
    }
    SubmissionFilter filter;
    filter.kind = kind;
    int total = 0;
    QSqlQuery count(db);
    count.prepare(countSql(filter));
    bindFilter(count, filter);
    if (!count.exec() || !count.next()) {
        return 0;
    }
    total = count.value(0).toInt();
    const int excess = total - qMax(0, keep);
    if (excess <= 0) {
        return 0;
    }
    QSqlQuery oldest(db);
    oldest.prepare(QStringLiteral("SELECT id FROM %1").arg(table) + whereSql(filter) +
                   QStringLiteral(" ORDER BY created ASC, id ASC LIMIT %1").arg(excess));
    bindFilter(oldest, filter);
    QStringList ids;
    if (oldest.exec()) {
        while (oldest.next()) {
            ids.append(oldest.value(0).toString());
        }
    }
    int removed = 0;
    for (const QString &id : ids) {
        QSqlQuery del(db);
        del.prepare(QStringLiteral("DELETE FROM %1 WHERE id = ? AND status = 'pending'").arg(table));
        del.addBindValue(id);
        if (del.exec() && del.numRowsAffected() > 0) {
            ++removed;
        }
    }
    return removed;
}

bool SqlSubmissionStore::acknowledge(const QString &id, const QString &by, qint64 at)
{
    QSqlDatabase db = provider();
    if (!ready || !db.isOpen()) {
        return false;
    }
    QSqlQuery query(db);
    query.prepare(acknowledgeSql());
    query.addBindValue(by);
    query.addBindValue(at);
    query.addBindValue(id);
    if (!query.exec()) {
        qWarning().noquote() << "Submissions: ack failed:" << query.lastError().text();
        return false;
    }
    return query.numRowsAffected() > 0;
}
