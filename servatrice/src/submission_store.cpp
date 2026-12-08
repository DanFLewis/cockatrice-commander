#include "submission_store.h"

#include <QMutexLocker>
#include <QRegularExpression>
#include <algorithm>

QString submissionKindName(SubmissionKind kind)
{
    switch (kind) {
        case SubmissionKind::PriorityDeck:
            return QStringLiteral("priority_deck");
        case SubmissionKind::IssueReport:
            return QStringLiteral("issue_report");
        case SubmissionKind::GapReport:
            return QStringLiteral("gap_report");
    }
    return QStringLiteral("priority_deck");
}

std::optional<SubmissionKind> submissionKindFromName(const QString &name)
{
    for (SubmissionKind kind :
         {SubmissionKind::PriorityDeck, SubmissionKind::IssueReport, SubmissionKind::GapReport}) {
        if (submissionKindName(kind) == name) {
            return kind;
        }
    }
    return std::nullopt;
}

QString formatSubmissionCursor(qint64 created, const QString &id)
{
    return QStringLiteral("%1:%2").arg(created).arg(id);
}

QString formatSubmissionCursor(const SubmissionItem &item)
{
    return formatSubmissionCursor(item.created, item.id);
}

std::optional<SubmissionCursor> parseSubmissionCursor(const QString &cursor)
{
    const int sep = cursor.indexOf(QLatin1Char(':'));
    if (sep <= 0 || sep + 1 >= cursor.size()) {
        return std::nullopt;
    }
    const QString tsPart = cursor.left(sep);
    const QString idPart = cursor.mid(sep + 1);
    static const QRegularExpression tsPattern(QStringLiteral("^\\d{1,12}$"));
    static const QRegularExpression idPattern(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9_-]{0,99}$"));
    if (!tsPattern.match(tsPart).hasMatch() || !idPattern.match(idPart).hasMatch()) {
        return std::nullopt;
    }
    bool ok = false;
    const qint64 created = tsPart.toLongLong(&ok);
    if (!ok || created < 0 || created > 4000000000LL) {
        return std::nullopt;
    }
    return SubmissionCursor{created, idPart};
}

namespace
{
bool older(const SubmissionItem &a, const SubmissionItem &b)
{
    return a.created != b.created ? a.created < b.created : a.id < b.id;
}
} // namespace

bool MemorySubmissionStore::insert(const SubmissionItem &item)
{
    QMutexLocker locker(&mutex);
    for (const SubmissionItem &row : rows) {
        if (row.id == item.id) {
            return false;
        }
    }
    SubmissionItem copy = item;
    copy.handled = false;
    rows.append(copy);
    return true;
}

QList<SubmissionItem> MemorySubmissionStore::matching(const SubmissionFilter &filter) const
{
    QList<SubmissionItem> out;
    for (const SubmissionItem &row : rows) {
        if (filter.kind && row.kind != *filter.kind) {
            continue;
        }
        if (filter.status == SubmissionFilter::Status::Pending && row.handled) {
            continue;
        }
        if (filter.status == SubmissionFilter::Status::Handled && !row.handled) {
            continue;
        }
        if (row.created < filter.since) {
            continue;
        }
        if (filter.after &&
            (row.created < filter.after->created ||
             (row.created == filter.after->created && row.id <= filter.after->id))) {
            continue;
        }
        out.append(row);
    }
    std::sort(out.begin(), out.end(), older);
    return out;
}

QList<SubmissionItem> MemorySubmissionStore::query(const SubmissionFilter &filter, int *total)
{
    QMutexLocker locker(&mutex);
    const QList<SubmissionItem> all = matching(filter);
    if (total) {
        *total = static_cast<int>(all.size());
    }
    return all.mid(qMax(0, filter.offset), qMax(0, filter.limit));
}

int MemorySubmissionStore::pruneOldestPending(SubmissionKind kind, int keep)
{
    QMutexLocker locker(&mutex);
    SubmissionFilter filter;
    filter.kind = kind;
    const QList<SubmissionItem> pending = matching(filter);
    int removed = 0;
    for (int i = 0; i < static_cast<int>(pending.size()) - qMax(0, keep); ++i) {
        for (int j = 0; j < rows.size(); ++j) {
            if (rows[j].id == pending[i].id) {
                rows.removeAt(j);
                ++removed;
                break;
            }
        }
    }
    return removed;
}

bool MemorySubmissionStore::acknowledge(const QString &id, const QString &by, qint64 at)
{
    QMutexLocker locker(&mutex);
    for (SubmissionItem &row : rows) {
        if (row.id == id && !row.handled) {
            row.handled = true;
            row.handledBy = by;
            row.handledAt = at;
            return true;
        }
    }
    return false;
}
