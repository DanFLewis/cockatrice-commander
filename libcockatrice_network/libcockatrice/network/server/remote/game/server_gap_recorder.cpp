#include "server_gap_recorder.h"

#include "server_game.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStringList>
#include <libcockatrice/rules/gap_report.h>

namespace gaplog
{

GapRecorder::GapRecorder()
    : key(QString::number(QRandomGenerator::global()->generate64(), 16)), started(QDateTime::currentDateTimeUtc())
{
}

void GapRecorder::record(const GapRecord &gap)
{
    ++recorded;
    const QString id = gap.code + QLatin1Char('\x1f') + gap.card + QLatin1Char('\x1f') + gap.ability;
    const auto it = index.constFind(id);
    if (it != index.constEnd()) {
        records[it.value()].count += 1;
        return;
    }
    if (records.size() >= MAX_DISTINCT) {
        return;
    }
    GapRecord entry = gap;
    entry.count = 1;
    index.insert(id, records.size());
    records.append(entry);
}

GapReport GapRecorder::snapshot() const
{
    GapReport report;
    report.gameKey = key;
    report.started = started;
    report.ended = QDateTime::currentDateTimeUtc();
    report.gaps = records;
    return report;
}

bool GapRecorder::flush(GapSink *sink, const QString &reason)
{
    if (records.isEmpty()) {
        return false;
    }
    if (sink) {
        GapReport report = snapshot();
        report.endReason = reason;
        sink->submit(report);
    }
    records.clear();
    index.clear();
    return true;
}

QByteArray FileGapSink::toJson(const GapReport &report)
{
    QJsonArray gaps;
    for (const GapRecord &g : report.gaps) {
        QJsonObject o;
        o.insert(QStringLiteral("code"), g.code);
        o.insert(QStringLiteral("card"), g.card);
        o.insert(QStringLiteral("ability"), g.ability);
        o.insert(QStringLiteral("api"), g.api);
        o.insert(QStringLiteral("detail"), g.detail);
        o.insert(QStringLiteral("trigger_mode"), g.triggerMode);
        o.insert(QStringLiteral("site"), g.site);
        o.insert(QStringLiteral("phase"), g.phase);
        o.insert(QStringLiteral("automation"), report.automation);
        o.insert(QStringLiteral("count"), g.count);
        gaps.append(o);
    }
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("game_key"), report.gameKey);
    root.insert(QStringLiteral("started"), report.started.toString(Qt::ISODate));
    root.insert(QStringLiteral("ended"), report.ended.toString(Qt::ISODate));
    root.insert(QStringLiteral("automation"), report.automation);
    root.insert(QStringLiteral("end_reason"), report.endReason);
    root.insert(QStringLiteral("gaps"), gaps);
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

void FileGapSink::submit(const GapReport &report)
{
    if (dir.isEmpty() || !QDir().mkpath(dir)) {
        return;
    }
    const QString name = QStringLiteral("gaps-%1-%2.json")
                             .arg(report.ended.toString(QStringLiteral("yyyyMMddTHHmmss")), report.gameKey);
    QSaveFile file(QDir(dir).filePath(name)); // temporary file, renamed on commit
    if (!file.open(QIODevice::WriteOnly)) {
        return;
    }
    file.write(toJson(report));
    file.commit();
}

namespace
{
/// Card names appear in refusal wording; replace them so the dedupe key and detail are the same for every card.
QString anonymise(QString text, const QString &card)
{
    if (!card.isEmpty()) {
        text.replace(card, QStringLiteral("CARDNAME"));
    }
    return text.left(300);
}
} // namespace

void recordGap(const Server_Game *game,
               const QString &code,
               const QString &card,
               const QString &ability,
               const QString &api,
               const QString &detail,
               const QString &site,
               const QString &triggerMode)
{
    if (!game || !game->getAutomateCardEffects()) {
        return; // with automation off nothing is automated, so nothing is a gap
    }
    GapRecord gap;
    gap.code = code;
    gap.card = card;
    gap.ability = ability;
    gap.api = api;
    gap.detail = anonymise(detail, card);
    gap.site = site;
    gap.triggerMode = triggerMode;
    gap.phase = game->getActivePhase();
    game->gapRecorder().record(gap);
}

void recordGaps(const Server_Game *game,
                const QStringList &reasons,
                const QString &card,
                const QString &ability,
                const QString &api,
                const QString &site)
{
    for (const QString &reason : reasons) {
        recordGap(game, reason, card, ability, api, {}, site);
    }
}

struct GapScope::Impl
{
    const Server_Game *game;
    QString card;
    QString ability;
    QString api;
    rules::GapHandlerScope handlers;
    Impl(const Server_Game *g, const QString &c, const QString &a, const QString &p)
        : game(g), card(c), ability(a), api(p), handlers(&Impl::onGap, this)
    {
    }
    static void onGap(void *context, const QString &code, const QString &detail)
    {
        const auto *self = static_cast<const Impl *>(context);
        recordGap(self->game, code, self->card, self->ability, self->api, detail, QStringLiteral("rules"));
    }
};

GapScope::GapScope(const Server_Game *game, const QString &card, const QString &ability, const QString &api)
    : impl(new Impl(game, card, ability, api))
{
}

GapScope::~GapScope()
{
    delete impl;
}

} // namespace gaplog
