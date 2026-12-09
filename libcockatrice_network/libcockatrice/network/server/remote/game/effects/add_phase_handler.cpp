// AddPhase (API-ADD-PHASE): the resolve side. The support side is libcockatrice/rules/effects/add_phase.cpp.
//
// Queues an extra phase (EXTRA-PHASES: Server_Game::extraPhaseQueue / takeExtraPhaseRedirect) to be inserted the
// next time the game leaves `AfterPhase$` forward (default: the phase this resolves in), `NumPhases$` times in a
// row, resuming at `FollowedBy$` (default: wherever the game would otherwise have gone) once they are all used.
// `ConditionPlayerTurn$ True`/`False` is a resolve-time gate (the ability does nothing when it fails, like any
// other condition), not an ongoing scope: the queue itself is cleared with the rest of this turn's phase
// bookkeeping at the next turn change, so an insertion never reaches into a later turn. Undo removes the queued
// entry, and is refused once it has redirected at least once (CR 500.something's "already happened" principle,
// mirrored from AddTurn/SkipTurn).

#include "../effect_handler.h"
#include "../effect_support.h"
#include "../server_game.h"
#include "../server_player.h"

#include <libcockatrice/rules/effects/add_phase.h>

namespace
{

const QString kFamily = QStringLiteral("AddPhase");
/// More copies than this in one resolve is refused: nobody means a hundred extra phases.
constexpr int kMaxPhases = 20;

class AddPhaseEffect : public PlannedEffect
{
public:
    AddPhaseEffect(Server_Game *_game, int _afterPhase, int _startPhase, int _exitPhase, int _followedByPhase, int _count)
        : game(_game), afterPhase(_afterPhase), startPhase(_startPhase), exitPhase(_exitPhase),
          followedByPhase(_followedByPhase), count(_count)
    {
    }

    void execute(GameEventStorage &, QList<ResolveUndoStep> &undoSteps) override
    {
        const int id = game->addExtraPhase(afterPhase, startPhase, exitPhase, followedByPhase, count);
        ResolveUndoStep step;
        step.kind = ResolveUndoStep::Handler;
        step.handler = kFamily;
        step.data.insert(QStringLiteral("id"), id);
        undoSteps.append(step);
    }

private:
    Server_Game *game;
    int afterPhase;
    int startPhase;
    int exitPhase;
    int followedByPhase;
    int count;
};

class AddPhaseHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("AddPhase")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        if (link.has(QStringLiteral("ConditionPlayerTurn"))) {
            const bool wantsOwnTurn = link.param(QStringLiteral("ConditionPlayerTurn")).trimmed() == QLatin1String("True");
            const bool isOwnTurn = ctx.caster && ctx.game->getActivePlayer() == ctx.caster->getPlayerId();
            if (wantsOwnTurn != isOwnTurn) {
                return {}; // the condition failed: this link does nothing, like any other Condition*.
            }
        }
        int startPhase = -1;
        if (!rules::addphase::phaseNumber(link.param(QStringLiteral("ExtraPhase")), &startPhase)) {
            return QStringLiteral("%1 has no ExtraPhase$ the server knows; resolve it by hand").arg(link.api);
        }
        const QString extraPhaseName = link.param(QStringLiteral("ExtraPhase"));
        const int exitPhase = rules::addphase::extraPhaseExit(extraPhaseName, startPhase);
        int afterPhase = ctx.game->getActivePhase();
        if (link.has(QStringLiteral("AfterPhase")) &&
            !rules::addphase::phaseNumber(link.param(QStringLiteral("AfterPhase")), &afterPhase)) {
            return QStringLiteral("%1 has no AfterPhase$ the server knows; resolve it by hand").arg(link.api);
        }
        int followedByPhase = -1;
        if (link.has(QStringLiteral("FollowedBy")) &&
            !rules::addphase::phaseNumber(link.param(QStringLiteral("FollowedBy")), &followedByPhase)) {
            return QStringLiteral("%1 has no FollowedBy$ the server knows; resolve it by hand").arg(link.api);
        }
        int count = 1;
        if (!effectsupport::amountOf(link, QStringLiteral("NumPhases"), ctx, &count, QStringLiteral("1"))) {
            return QStringLiteral("%1 has a number of phases the server can't work out; resolve it by hand")
                .arg(link.api);
        }
        if (count > kMaxPhases) {
            return QStringLiteral("%1 names %2 extra phases; do it by hand").arg(link.api).arg(count);
        }
        if (count <= 0) {
            return {};
        }
        out.effects.append(
            std::make_shared<AddPhaseEffect>(ctx.game, afterPhase, startPhase, exitPhase, followedByPhase, count));
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        if (game->extraPhaseStarted(step.data.value(QStringLiteral("id")).toInt())) {
            return QStringLiteral("an extra phase from this effect has already started");
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &) const override
    {
        game->removeExtraPhase(step.data.value(QStringLiteral("id")).toInt());
    }
};

} // namespace

namespace effecthandlers
{
std::shared_ptr<const EffectHandler> makeAddPhaseHandler(); // declared in effect_handler.cpp, not the header
}

std::shared_ptr<const EffectHandler> effecthandlers::makeAddPhaseHandler()
{
    return std::make_shared<AddPhaseHandler>();
}
