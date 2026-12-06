#include "priority_deck_submitter.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QStringList>

namespace
{
PriorityDeckOutcome refusal(PriorityDeckOutcome::Status status, const QString &message)
{
    PriorityDeckOutcome outcome;
    outcome.status = status;
    outcome.message = message;
    return outcome;
}

PriorityDeckOutcome invalid(const QString &message)
{
    return refusal(PriorityDeckOutcome::Status::Invalid, message);
}
} // namespace

PriorityDeckConfig PriorityDeckConfig::fromSettings(const Getter &get)
{
    PriorityDeckConfig config;
    config.submissionsPath = get(QStringLiteral("priority_decks/submissions_path"), QString()).toString().trimmed();
    config.maxPerDay = qMax(0, get(QStringLiteral("priority_decks/max_per_day"), 5).toInt());
    return config;
}

PriorityDeckSubmitter::PriorityDeckSubmitter(PriorityDeckConfig config) : cfg(std::move(config))
{
}

QString PriorityDeckSubmitter::cleanLine(const QString &text)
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

QString PriorityDeckSubmitter::slugify(const QString &text)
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

PriorityDeckOutcome PriorityDeckSubmitter::submit(const PriorityDeckInput &input, const QDateTime &now)
{
    using Status = PriorityDeckOutcome::Status;
    if (!cfg.isEnabled()) {
        return refusal(Status::NotConfigured, QStringLiteral("Priority deck submissions are not enabled on this server."));
    }

    const QString name = cleanLine(input.deckName);
    if (name.isEmpty()) {
        return invalid(QStringLiteral("The deck needs a name."));
    }
    if (name.size() > maxDeckNameLength) {
        return invalid(QStringLiteral("The deck name is longer than %1 characters.").arg(maxDeckNameLength));
    }

    QStringList commanders;
    static const QRegularExpression plusSeparator(QStringLiteral("(?:^|\\s)\\+(?:\\s|$)"));
    for (const QString &part : cleanLine(input.commander).split(plusSeparator)) {
        const QString trimmed = part.trimmed();
        if (!trimmed.isEmpty()) {
            commanders.append(trimmed);
        }
    }
    if (commanders.isEmpty()) {
        return invalid(QStringLiteral("The deck needs a commander."));
    }
    const QString commander = commanders.join(QStringLiteral(" + "));
    if (commander.size() > maxCommanderLength || commanders.size() > 4) {
        return invalid(QStringLiteral("Too many commanders or the commander name is longer than %1 characters.")
                           .arg(maxCommanderLength));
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
    const QStringList rawLines = input.decklist.split(QLatin1Char('\n'));
    for (const QString &raw : rawLines) {
        const QString line = cleanLine(raw);
        if (line.isEmpty()) {
            continue;
        }
        const auto match = cardLine.match(line);
        if (!match.hasMatch()) {
            return invalid(QStringLiteral("This line is not in the form \"1 Card Name\": %1").arg(line.left(60)));
        }
        const int count = match.captured(1).toInt();
        const QString cardName = match.captured(2).trimmed();
        if (count < 1 || count > maxCardCount || cardName.size() > maxCardNameLength ||
            cardName.startsWith(QLatin1Char('#'))) {
            return invalid(QStringLiteral("This card line has a bad count or name: %1").arg(line.left(60)));
        }
        cards.append(QStringLiteral("%1 %2").arg(count).arg(cardName));
        if (cards.size() > maxCardLines) {
            return invalid(QStringLiteral("The decklist has more than %1 card lines.").arg(maxCardLines));
        }
    }
    if (cards.isEmpty()) {
        return invalid(QStringLiteral("The decklist is empty."));
    }

    // Validation is done: only a stored submission uses up the daily allowance (counted after the write).
    const QString userKey = input.userName.toLower();
    const qint64 nowSecs = now.toSecsSinceEpoch();
    if (limiter.isBlockedAt(userKey, cfg.maxPerDay, daySeconds, nowSecs)) {
        PriorityDeckOutcome outcome = refusal(
            Status::RateLimited, QStringLiteral("You can submit at most %1 decks per day.").arg(cfg.maxPerDay));
        outcome.retryAfterSeconds = limiter.retryAfterSecondsAt(userKey, cfg.maxPerDay, daySeconds, nowSecs);
        return outcome;
    }

    QStringList lines;
    lines << QStringLiteral("# name: %1").arg(name) << QStringLiteral("# commander: %1").arg(commander);
    if (!url.isEmpty()) {
        lines << QStringLiteral("# url: %1").arg(url);
    }
    lines << QStringLiteral("# submitted_by: %1").arg(cleanLine(input.userName));
    if (!notes.isEmpty()) {
        lines << QStringLiteral("# notes: %1").arg(notes);
    }
    lines << cards;
    const QByteArray data = (lines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8();

    QDir dir(cfg.submissionsPath);
    if (!dir.mkpath(QStringLiteral("."))) {
        return refusal(Status::Failed, QStringLiteral("The server could not store the deck."));
    }
    const QString stem =
        slugify(name) + QLatin1Char('-') + now.toUTC().toString(QStringLiteral("yyyyMMdd'T'HHmmss'Z'"));
    QString fileName = stem + QStringLiteral(".txt");
    for (int i = 2; dir.exists(fileName) && i < 1000; ++i) {
        fileName = QStringLiteral("%1-%2.txt").arg(stem).arg(i);
    }
    const QString tmpPath = dir.filePath(fileName + QStringLiteral(".tmp"));
    QFile tmp(tmpPath);
    if (dir.exists(fileName) || !tmp.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
        tmp.write(data) != data.size() || !tmp.flush()) {
        tmp.close();
        QFile::remove(tmpPath);
        return refusal(Status::Failed, QStringLiteral("The server could not store the deck."));
    }
    tmp.close();
    if (!QFile::rename(tmpPath, dir.filePath(fileName))) {
        QFile::remove(tmpPath);
        return refusal(Status::Failed, QStringLiteral("The server could not store the deck."));
    }

    limiter.recordAttemptAt(userKey, cfg.maxPerDay, daySeconds, nowSecs);
    PriorityDeckOutcome outcome;
    outcome.status = Status::Ok;
    outcome.cardLines = static_cast<int>(cards.size());
    outcome.fileName = fileName;
    return outcome;
}
