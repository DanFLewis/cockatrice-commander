// AddTurn and SkipTurn: the resolve side. The support side is libcockatrice/rules/effects/extra_turn.cpp.
//
// AddTurn queues NumTurns$ extra turns for each named player (CR 500.7): they are taken right after the current turn,
// the most recently added first. SkipTurn makes each named player skip their next NumTurns$ turns (CR 500.11). The
// state is Server_Game::extraTurnQueue / turnsToSkip; undo takes back exactly what the resolve added, and refuses
// once one of those extra turns has started or one of those skips has been used.

#include "../effect_handler.h"
#include "../effect_support.h"
#include "../server_game.h"
#include "../server_player.h"

#include <QStringList>

using effecthandlers::findLivePlayer;

namespace
{

const QString kFamily = QStringLiteral("ExtraTurn");
/// More turns than this in one resolve is refused: nobody means a hundred extra turns.
constexpr int kMaxTurns = 20;

class ExtraTurnEffect : public PlannedEffect
{
public:
    ExtraTurnEffect(Server_Game *_game, QList<int> _players, int _count, bool _skip)
        : game(_game), players(std::move(_players)), count(_count), skip(_skip)
    {
    }

    void execute(GameEventStorage &, QList<ResolveUndoStep> &undoSteps) override
    {
        QStringList entries;
        for (int id : players) {
            if (skip) {
                game->addTurnsToSkip(id, count);
            } else {
                game->addExtraTurns(id, count);
            }
            entries.append(QString::number(id));
        }
        ResolveUndoStep step;
        step.kind = ResolveUndoStep::Handler;
        step.handler = kFamily;
        step.playerId = players.first();
        step.data.insert(QStringLiteral("players"), entries);
        step.data.insert(QStringLiteral("count"), count);
        step.data.insert(QStringLiteral("skip"), skip);
        undoSteps.append(step);
    }

private:
    Server_Game *game;
    QList<int> players;
    int count;
    bool skip;
};

class ExtraTurnHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("AddTurn"), QStringLiteral("SkipTurn")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        QList<Server_Player *> affected;
        if (ctx.targeted) {
            if (!ctx.targetPlayer) {
                return QStringLiteral("%1 needs a player target, not a card").arg(link.api);
            }
            affected.append(ctx.targetPlayer);
        } else if (ctx.definedPlayers) {
            affected = ctx.definedPlayers(link.param(QStringLiteral("Defined"), QStringLiteral("You")).trimmed());
        }
        if (affected.isEmpty()) {
            return {};
        }
        int count = 1;
        if (!effectsupport::amountOf(link, QStringLiteral("NumTurns"), ctx, &count, QStringLiteral("1"))) {
            return QStringLiteral("%1 has a number of turns the server can't work out; resolve it by hand")
                .arg(link.api);
        }
        if (count > kMaxTurns) {
            return QStringLiteral("%1 names %2 turns; do it by hand").arg(link.api).arg(count);
        }
        if (count <= 0) {
            return {};
        }
        QList<int> ids;
        for (const Server_Player *p : affected) {
            ids.append(p->getPlayerId());
        }
        out.effects.append(
            std::make_shared<ExtraTurnEffect>(ctx.game, ids, count, link.api == QLatin1String("SkipTurn")));
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        const int count = step.data.value(QStringLiteral("count")).toInt();
        const bool skip = step.data.value(QStringLiteral("skip")).toBool();
        QMap<int, int> need;
        for (const QString &id : step.data.value(QStringLiteral("players")).toStringList()) {
            need[id.toInt()] += count;
        }
        for (auto it = need.constBegin(); it != need.constEnd(); ++it) {
            const int have = skip ? game->getTurnsToSkip(it.key()) : game->getExtraTurnQueue().count(it.key());
            if (have < it.value()) {
                return skip ? QStringLiteral("a skipped turn from this effect has already been skipped")
                            : QStringLiteral("an extra turn from this effect has already started");
            }
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &) const override
    {
        const int count = step.data.value(QStringLiteral("count")).toInt();
        const bool skip = step.data.value(QStringLiteral("skip")).toBool();
        for (const QString &id : step.data.value(QStringLiteral("players")).toStringList()) {
            if (skip) {
                game->removeTurnsToSkip(id.toInt(), count);
            } else {
                game->removeExtraTurns(id.toInt(), count);
            }
        }
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeExtraTurnHandler()
{
    return std::make_shared<ExtraTurnHandler>();
}
