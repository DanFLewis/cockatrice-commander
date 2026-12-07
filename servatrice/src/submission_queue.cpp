#include "submission_queue.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMutexLocker>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <algorithm>

namespace
{
SubmissionOutcome refusal(SubmissionOutcome::Status status, const QString &message)
{
    SubmissionOutcome outcome;
    outcome.status = status;
    outcome.message = message;
    return outcome;
}

SubmissionOutcome invalid(const QString &message)
{
    return refusal(SubmissionOutcome::Status::Invalid, message);
}

QString kindName(SubmissionKind kind)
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

QString idPrefix(SubmissionKind kind)
{
    switch (kind) {
        case SubmissionKind::PriorityDeck:
            return QStringLiteral("deck");
        case SubmissionKind::IssueReport:
            return QStringLiteral("issue");
        case SubmissionKind::GapReport:
            return QStringLiteral("gap");
    }
    return QStringLiteral("deck");
}

QString foldName(const QString &name)
{
    return name.simplified().toLower();
}
} // namespace

SubmissionsConfig SubmissionsConfig::fromSettings(const Getter &get, const QString &defaultPath)
{
    SubmissionsConfig config;
    const QVariant path = get(QStringLiteral("submissions/queue_path"), QVariant());
    // Unset -> on at the default location. Present but empty -> off.
    config.queuePath = path.isValid() && !path.isNull() ? path.toString().trimmed() : defaultPath;
    config.maxPerDay = qMax(0, get(QStringLiteral("submissions/max_per_day"), 5).toInt());
    config.maxPendingGaps = qMax(0, get(QStringLiteral("submissions/max_pending_gaps"), 2000).toInt());
    return config;
}

SubmissionQueue::SubmissionQueue(SubmissionsConfig config, QString version)
    : cfg(std::move(config)), serverVersion(std::move(version))
{
}

QString SubmissionQueue::cleanLine(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (const QChar c : text) {
        if (c == QLatin1Char('\n') || c == QLatin1Char('\r') || c == QLatin1Char('\t')) {
            out.append(QLatin1Char(' '));
        } else if (c.category() == QChar::Other_Control || c.category() == QChar::Other_Format ||
                   c == QChar::LineSeparator || c == QChar::ParagraphSeparator) {
            continue;
        } else {
            out.append(c);
        }
    }
    return out.simplified();
}

QString SubmissionQueue::cleanText(const QString &text)
{
    QString normalized = text;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    QString out;
    out.reserve(normalized.size());
    for (const QChar c : normalized) {
        if (c == QLatin1Char('\n') || c == QLatin1Char('\t')) {
            out.append(c);
        } else if (c.category() == QChar::Other_Control || c.category() == QChar::Other_Format ||
                   c == QChar::LineSeparator || c == QChar::ParagraphSeparator) {
            continue;
        } else {
            out.append(c);
        }
    }
    return out.trimmed();
}

QString SubmissionQueue::slugify(const QString &text)
{
    QString slug = text.toLower();
    slug.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
    slug = slug.left(60);
    while (slug.startsWith(QLatin1Char('-'))) {
        slug.remove(0, 1);
    }
    while (slug.endsWith(QLatin1Char('-'))) {
        slug.chop(1);
    }
    return slug.isEmpty() ? QStringLiteral("deck") : slug;
}

bool SubmissionQueue::isValidId(const QString &id)
{
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9_-]{0,99}$"));
    return pattern.match(id).hasMatch();
}

SubmissionOutcome SubmissionQueue::refuseIfOff() const
{
    SubmissionOutcome outcome;
    if (!cfg.isEnabled()) {
        outcome = refusal(SubmissionOutcome::Status::NotConfigured,
                          QStringLiteral("Submissions are not enabled on this server."));
    } else {
        outcome.status = SubmissionOutcome::Status::Ok;
    }
    return outcome;
}

SubmissionOutcome SubmissionQueue::rateLimited(const QString &limitKey, qint64 nowSecs, const QString &what) const
{
    SubmissionOutcome outcome =
        refusal(SubmissionOutcome::Status::RateLimited,
                QStringLiteral("You can submit at most %1 %2 per day.").arg(cfg.maxPerDay).arg(what));
    outcome.retryAfterSeconds = limiter.retryAfterSecondsAt(limitKey, cfg.maxPerDay, daySeconds, nowSecs);
    return outcome;
}

QString SubmissionQueue::newId(SubmissionKind kind, const QDateTime &now) const
{
    return QStringLiteral("%1-%2-%3")
        .arg(idPrefix(kind), now.toUTC().toString(QStringLiteral("yyyyMMdd'T'HHmmss'Z'")))
        .arg(QRandomGenerator::global()->generate(), 8, 16, QLatin1Char('0'));
}

QJsonObject
SubmissionQueue::baseItem(SubmissionKind kind, const QString &id, const QString &userName, const QDateTime &now) const
{
    QJsonObject item;
    item.insert(QStringLiteral("id"), id);
    item.insert(QStringLiteral("kind"), kindName(kind));
    item.insert(QStringLiteral("created"), now.toUTC().toString(Qt::ISODate));
    item.insert(QStringLiteral("created_unix"), static_cast<double>(now.toSecsSinceEpoch()));
    item.insert(QStringLiteral("submitter"), cleanLine(userName));
    item.insert(QStringLiteral("server_version"), serverVersion);
    return item;
}

bool SubmissionQueue::writeItem(const QString &id, const QJsonObject &item) const
{
    QDir dir(cfg.queuePath);
    if (!dir.mkpath(QStringLiteral("."))) {
        return false;
    }
    const QString finalPath = dir.filePath(id + QStringLiteral(".json"));
    if (QFile::exists(finalPath)) {
        return false;
    }
    const QByteArray data = QJsonDocument(item).toJson(QJsonDocument::Indented);
    const QString tmpPath = dir.filePath(id + QStringLiteral(".tmp"));
    QFile tmp(tmpPath);
    if (!tmp.open(QIODevice::WriteOnly | QIODevice::Truncate) || tmp.write(data) != data.size() || !tmp.flush()) {
        tmp.close();
        QFile::remove(tmpPath);
        return false;
    }
    tmp.close();
    if (!QFile::rename(tmpPath, finalPath)) {
        QFile::remove(tmpPath);
        return false;
    }
    return true;
}

bool SubmissionQueue::hasPendingDeckKey(const QString &deckKey) const
{
    const QDir dir(cfg.queuePath);
    for (const QString &name : dir.entryList({QStringLiteral("deck-*.json")}, QDir::Files)) {
        QFile f(dir.filePath(name));
        if (!f.open(QIODevice::ReadOnly)) {
            continue;
        }
        const QJsonObject item = QJsonDocument::fromJson(f.readAll()).object();
        if (item.value(QStringLiteral("deck_key")).toString() == deckKey) {
            return true;
        }
    }
    return false;
}

SubmissionOutcome SubmissionQueue::submitDeck(const PriorityDeckInput &input, const QDateTime &now)
{
    using Status = SubmissionOutcome::Status;
    if (SubmissionOutcome off = refuseIfOff(); off.status != Status::Ok) {
        return off;
    }

    const QString name = cleanLine(input.deckName);
    if (name.isEmpty()) {
        return invalid(QStringLiteral("The deck needs a name."));
    }
    if (name.size() > maxDeckNameLength) {
        return invalid(QStringLiteral("The deck name is longer than %1 characters.").arg(maxDeckNameLength));
    }

    const QString url = cleanLine(input.url);
    if (!url.isEmpty() &&
        (url.size() > maxUrlLength || url.contains(QLatin1Char(' ')) ||
         !(url.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
           url.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)))) {
        return invalid(QStringLiteral("The URL must be an http(s) link of at most %1 characters.").arg(maxUrlLength));
    }

    const QString notes = cleanLine(input.notes);
    if (notes.size() > maxNotesLength) {
        return invalid(QStringLiteral("The notes are longer than %1 characters.").arg(maxNotesLength));
    }

    static const QRegularExpression cardLine(QStringLiteral("^(\\d{1,3})\\s*x?\\s+(\\S.*)$"),
                                             QRegularExpression::CaseInsensitiveOption);
    QStringList cards;
    QStringList keyParts;
    QStringList cardNames;
    for (const QString &raw : input.decklist.split(QLatin1Char('\n'))) {
        const QString line = cleanLine(raw);
        if (line.isEmpty()) {
            continue;
        }
        const auto match = cardLine.match(line);
        if (!match.hasMatch()) {
            return invalid(QStringLiteral("The decklist does not parse. This line is not in the form "
                                          "\"1 Card Name\": %1")
                               .arg(line.left(60)));
        }
        const int count = match.captured(1).toInt();
        const QString cardName = match.captured(2).trimmed();
        if (count < 1 || count > maxCardCount || cardName.size() > maxCardNameLength ||
            cardName.startsWith(QLatin1Char('#'))) {
            return invalid(QStringLiteral("This card line has a bad count or name: %1").arg(line.left(60)));
        }
        cards.append(QStringLiteral("%1 %2").arg(count).arg(cardName));
        keyParts.append(QStringLiteral("%1 %2").arg(count).arg(foldName(cardName)));
        cardNames.append(foldName(cardName));
        if (cards.size() > maxCardLines) {
            return invalid(QStringLiteral("The decklist has more than %1 card lines.").arg(maxCardLines));
        }
    }
    if (cards.isEmpty()) {
        return invalid(QStringLiteral("The decklist is empty."));
    }

    // Commander: the banner card wins when it is in the decklist, else the given field.
    QString commander;
    const QString banner = cleanLine(input.bannerCard);
    if (!banner.isEmpty() && cardNames.contains(foldName(banner))) {
        commander = banner;
    } else {
        QStringList commanders;
        static const QRegularExpression plusSeparator(QStringLiteral("(?:^|\\s)\\+(?:\\s|$)"));
        for (const QString &part : cleanLine(input.commander).split(plusSeparator)) {
            const QString trimmed = part.trimmed();
            if (!trimmed.isEmpty()) {
                commanders.append(trimmed);
            }
        }
        commander = commanders.join(QStringLiteral(" + "));
        if (commanders.size() > 4 || commander.size() > maxCommanderLength) {
            return invalid(QStringLiteral("Too many commanders or the commander name is longer than %1 characters.")
                               .arg(maxCommanderLength));
        }
    }
    if (commander.isEmpty()) {
        return invalid(QStringLiteral("No commander was found: the banner card is not in the decklist and no "
                                      "commander was given."));
    }

    keyParts.sort();
    const QString deckKey = QString::fromLatin1(
        QCryptographicHash::hash(keyParts.join(QLatin1Char('\n')).toUtf8(), QCryptographicHash::Sha256).toHex());

    const QString limitKey = QStringLiteral("deck:") + input.userName.toLower();
    const qint64 nowSecs = now.toSecsSinceEpoch();

    QMutexLocker locker(&mutex);
    if (limiter.isBlockedAt(limitKey, cfg.maxPerDay, daySeconds, nowSecs)) {
        return rateLimited(limitKey, nowSecs, QStringLiteral("decks"));
    }
    if (hasPendingDeckKey(deckKey)) {
        return invalid(QStringLiteral("This exact deck is already waiting in the queue."));
    }

    const QString id = newId(SubmissionKind::PriorityDeck, now);
    QJsonObject item = baseItem(SubmissionKind::PriorityDeck, id, input.userName, now);
    item.insert(QStringLiteral("deck_name"), name);
    item.insert(QStringLiteral("commander"), commander);
    item.insert(QStringLiteral("url"), url);
    item.insert(QStringLiteral("notes"), notes);
    item.insert(QStringLiteral("decklist"), cards.join(QLatin1Char('\n')));
    item.insert(QStringLiteral("card_lines"), static_cast<int>(cards.size()));
    item.insert(QStringLiteral("deck_key"), deckKey);
    if (!writeItem(id, item)) {
        return refusal(Status::Failed, QStringLiteral("The server could not store the deck."));
    }

    // Only a stored submission uses up the daily allowance.
    limiter.recordAttemptAt(limitKey, cfg.maxPerDay, daySeconds, nowSecs);
    SubmissionOutcome outcome;
    outcome.status = Status::Ok;
    outcome.cardLines = static_cast<int>(cards.size());
    outcome.itemId = id;
    return outcome;
}

SubmissionOutcome SubmissionQueue::submitIssue(const QueuedIssueInput &input, const QDateTime &now)
{
    using Status = SubmissionOutcome::Status;
    if (SubmissionOutcome off = refuseIfOff(); off.status != Status::Ok) {
        return off;
    }

    const QString title = cleanLine(input.title);
    if (title.isEmpty()) {
        return invalid(QStringLiteral("The report needs a title."));
    }
    if (title.size() > maxTitleLength) {
        return invalid(QStringLiteral("The title is longer than %1 characters.").arg(maxTitleLength));
    }
    const QString body = cleanText(input.body);
    if (body.isEmpty()) {
        return invalid(QStringLiteral("The report needs a description."));
    }
    if (body.size() > maxBodyLength) {
        return invalid(QStringLiteral("The description is longer than %1 characters.").arg(maxBodyLength));
    }

    const QString limitKey = QStringLiteral("issue:") + input.userName.toLower();
    const qint64 nowSecs = now.toSecsSinceEpoch();

    QMutexLocker locker(&mutex);
    if (limiter.isBlockedAt(limitKey, cfg.maxPerDay, daySeconds, nowSecs)) {
        return rateLimited(limitKey, nowSecs, QStringLiteral("reports"));
    }

    const QString id = newId(SubmissionKind::IssueReport, now);
    QJsonObject item = baseItem(SubmissionKind::IssueReport, id, input.userName, now);
    item.insert(QStringLiteral("title"), title);
    item.insert(QStringLiteral("body"), body);
    if (input.gameId >= 0) {
        item.insert(QStringLiteral("game_id"), input.gameId);
    }
    item.insert(QStringLiteral("client_version"), cleanLine(input.clientVersion).left(100));
    if (!writeItem(id, item)) {
        return refusal(Status::Failed, QStringLiteral("The server could not store the report."));
    }

    limiter.recordAttemptAt(limitKey, cfg.maxPerDay, daySeconds, nowSecs);
    SubmissionOutcome outcome;
    outcome.status = Status::Ok;
    outcome.itemId = id;
    return outcome;
}

SubmissionOutcome SubmissionQueue::enqueueGap(const QJsonObject &payload, const QDateTime &now)
{
    using Status = SubmissionOutcome::Status;
    if (SubmissionOutcome off = refuseIfOff(); off.status != Status::Ok) {
        return off;
    }
    if (payload.isEmpty() || cfg.maxPendingGaps <= 0) {
        return refusal(Status::Invalid, QStringLiteral("Nothing to queue."));
    }

    QMutexLocker locker(&mutex);
    const QDir dir(cfg.queuePath);
    // Make room first: ids start with a UTC timestamp, so name order is age order.
    QStringList pending = dir.entryList({QStringLiteral("gap-*.json")}, QDir::Files, QDir::Name);
    while (pending.size() >= cfg.maxPendingGaps) {
        QFile::remove(dir.filePath(pending.takeFirst()));
    }

    const QString id = newId(SubmissionKind::GapReport, now);
    QJsonObject item = baseItem(SubmissionKind::GapReport, id, QStringLiteral("server"), now);
    for (auto it = payload.constBegin(); it != payload.constEnd(); ++it) {
        if (!item.contains(it.key())) { // the queue's own fields (id, kind, created, ...) always win
            item.insert(it.key(), it.value());
        }
    }
    if (!writeItem(id, item)) {
        return refusal(Status::Failed, QStringLiteral("The server could not store the gap report."));
    }
    SubmissionOutcome outcome;
    outcome.status = Status::Ok;
    outcome.itemId = id;
    return outcome;
}

SubmissionList SubmissionQueue::list(int limit) const
{
    SubmissionList result;
    if (!cfg.isEnabled()) {
        return result;
    }
    limit = std::clamp(limit, 1, static_cast<int>(maxListLimit));

    QMutexLocker locker(&mutex);
    const QDir dir(cfg.queuePath);
    QList<SubmissionItem> all;
    for (const QString &name : dir.entryList({QStringLiteral("*.json")}, QDir::Files)) {
        QFile f(dir.filePath(name));
        if (!f.open(QIODevice::ReadOnly)) {
            continue;
        }
        const QJsonObject item = QJsonDocument::fromJson(f.readAll()).object();
        SubmissionItem out;
        out.id = item.value(QStringLiteral("id")).toString();
        if (out.id.isEmpty() || out.id + QStringLiteral(".json") != name) {
            continue; // not one of ours
        }
        const QString kindText = item.value(QStringLiteral("kind")).toString();
        out.kind = kindText == kindName(SubmissionKind::IssueReport) ? SubmissionKind::IssueReport
                   : kindText == kindName(SubmissionKind::GapReport) ? SubmissionKind::GapReport
                                                                     : SubmissionKind::PriorityDeck;
        out.created = static_cast<qint64>(item.value(QStringLiteral("created_unix")).toDouble());
        out.submitter = item.value(QStringLiteral("submitter")).toString();
        out.payloadJson = QString::fromUtf8(QJsonDocument(item).toJson(QJsonDocument::Compact));
        all.append(out);
    }
    std::sort(all.begin(), all.end(), [](const SubmissionItem &a, const SubmissionItem &b) {
        return a.created != b.created ? a.created < b.created : a.id < b.id;
    });
    result.more = qMax(0, static_cast<int>(all.size()) - limit);
    result.items = all.mid(0, limit);
    return result;
}

SubmissionAckResult SubmissionQueue::acknowledge(const QStringList &ids)
{
    SubmissionAckResult result;
    if (!cfg.isEnabled()) {
        result.ignored = static_cast<int>(ids.size());
        return result;
    }
    QMutexLocker locker(&mutex);
    const QDir dir(cfg.queuePath);
    for (const QString &id : ids) {
        const QString source = dir.filePath(id + QStringLiteral(".json"));
        if (!isValidId(id) || !QFile::exists(source) || !dir.mkpath(QStringLiteral("handled"))) {
            ++result.ignored;
            continue;
        }
        const QString target = dir.filePath(QStringLiteral("handled/") + id + QStringLiteral(".json"));
        QFile::remove(target); // an id is unique, so a leftover can only be a copy of this same item
        if (QFile::rename(source, target)) {
            ++result.acked;
        } else {
            ++result.ignored;
        }
    }
    return result;
}
