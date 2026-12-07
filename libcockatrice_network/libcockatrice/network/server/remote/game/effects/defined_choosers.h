#ifndef EFFECTS_DEFINED_CHOOSERS_H
#define EFFECTS_DEFINED_CHOOSERS_H

// CHANGEZONE-V5: `DefinedPlayer$` on an untargeted ChangeZone pick or search. Each named player makes their own pick
// from their own zone ("each player searches their library", "target opponent puts a creature from their hand onto the
// battlefield"); `You` or no DefinedPlayer$ is the caster alone. Players act in the order of ctx.players (turn order).

#include "../defined_resolver.h"
#include "../effect_handler.h"
#include "../server_player.h"

#include <QList>
#include <QString>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/player_spec.h>

namespace effecthandlers
{

/// The players who act for @p link, conceded ones dropped. Returns a refusal reason (with @p out empty) for a form the
/// server does not read; an empty @p out with an empty return means nobody is left to act.
inline QString
definedChoosers(const rules::ScriptAbility &link, const EffectPlanContext &ctx, QList<Server_Player *> &out)
{
    const QString who = link.param(QStringLiteral("DefinedPlayer")).trimmed();
    if (who.isEmpty() || who == QLatin1String("You")) {
        if (ctx.caster) {
            out.append(ctx.caster);
        }
        return {};
    }
    QList<Server_Player *> named;
    if (const QString reason = definedresolver::resolvePlayers(rules::PlayerSpec::parse(who), ctx, named);
        !reason.isEmpty()) {
        return reason;
    }
    for (Server_Player *p : named) {
        if (p && !p->getConceded()) {
            out.append(p);
        }
    }
    return {};
}

/// Runs @p planOne(player, ctx) for each acting player in order. The resolver stops at the first unanswered question,
/// so planning stops there too (a later player's question must not replace it).
template <class PlanOne>
QString planForChoosers(const rules::ScriptAbility &link, const EffectPlanContext &ctx, PlanOne &&planOne)
{
    QList<Server_Player *> choosers;
    if (const QString reason = definedChoosers(link, ctx, choosers); !reason.isEmpty()) {
        return reason;
    }
    bool stopped = false;
    EffectPlanContext inner = ctx;
    inner.ask = [&](const PromptSpec &spec, QStringList &keys) {
        if (ctx.ask(spec, keys)) {
            return true;
        }
        stopped = true;
        return false;
    };
    for (Server_Player *player : choosers) {
        if (const QString reason = planOne(player, inner); !reason.isEmpty()) {
            return reason;
        }
        if (stopped) {
            break;
        }
    }
    return {};
}

} // namespace effecthandlers

#endif
