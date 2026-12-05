// Effect (static abilities until end of turn): the resolve side. The support side is
// libcockatrice/rules/effects/effect_static.cpp. A resolved Effect adds one EffectStatic (ids and the SVar name,
// see server_effect_statics.h) to the game's list; the P/T, keyword and combat-restriction computes read it like a
// permanent's `S:` line, and the turn-ended hook clears it. Generic over every card: the static comes from the
// source card's script and no card name is looked at.

#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_effect_statics.h"
#include "../server_game.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/effects/effect_static.h>

namespace
{

const QString kFamily = QStringLiteral("EffectStatic");

EffectStatic entryOf(const ResolveUndoStep &step)
{
    EffectStatic entry;
    entry.controllerId = step.playerId;
    entry.sourcePlayerId = step.data.value(QStringLiteral("sourcePlayerId")).toInt();
    entry.sourceCardId = step.cardId;
    entry.statics = step.data.value(QStringLiteral("svar")).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
    entry.replacements = step.data.value(QStringLiteral("replacements")).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
    entry.id = step.data.value(QStringLiteral("effectId")).toInt();
    entry.triggers = step.data.value(QStringLiteral("triggers")).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
    entry.permanent = step.data.value(QStringLiteral("permanent")).toBool();
    return entry;
}

class EffectStaticEffect : public PlannedEffect
{
public:
    EffectStaticEffect(Server_Game *_game, const EffectStatic &_entry) : game(_game), entry(_entry)
    {
    }

    void execute(GameEventStorage &, QList<ResolveUndoStep> &undoSteps) override
    {
        entry.id = game->addEffectStatic(entry);
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        undoStep.playerId = entry.controllerId;
        undoStep.cardId = entry.sourceCardId;
        undoStep.data.insert(QStringLiteral("sourcePlayerId"), entry.sourcePlayerId);
        undoStep.data.insert(QStringLiteral("svar"), entry.statics.join(QLatin1Char(',')));
        undoStep.data.insert(QStringLiteral("replacements"), entry.replacements.join(QLatin1Char(',')));
        undoStep.data.insert(QStringLiteral("effectId"), entry.id);
        undoStep.data.insert(QStringLiteral("triggers"), entry.triggers.join(QLatin1Char(',')));
        undoStep.data.insert(QStringLiteral("permanent"), entry.permanent);
        undoSteps.append(undoStep);
    }

private:
    Server_Game *game;
    EffectStatic entry;
};

class EffectStaticHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("Effect")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        const rules::CardFace *spellFace = ctx.spell ? serverrules::faceOf(*ctx.library, ctx.spell) : nullptr;
        const QMap<QString, QString> *svars = ctx.svars ? ctx.svars : spellFace ? &spellFace->svars : nullptr;
        if (!svars) {
            return QStringLiteral("this effect's script is not known; apply it by hand");
        }
        const rules::EffectStaticSpec spec = rules::EffectStaticSpec::parse(link, *svars);
        if (!spec.supported()) {
            return QStringLiteral("this effect's static ability is applied by hand");
        }
        // The card whose script the computes will read the static from: the spell itself, or for an offered
        // trigger the permanent it came from.
        const Server_Card *source = ctx.spell && !ctx.spell->isOfferedTrigger() ? ctx.spell : ctx.sourcePermanent;
        if (!source || !source->getZone() || !source->getZone()->getPlayer()) {
            return QStringLiteral("the source of this effect has left; apply it by hand");
        }
        const rules::CardFace *sourceFace = serverrules::faceOf(*ctx.library, source);
        if (!sourceFace) {
            return QStringLiteral("the face this effect comes from is not known; apply it by hand");
        }
        for (const QString &name : spec.triggers + spec.statics + spec.replacements) {
            if (sourceFace->svars.value(name) != svars->value(name)) {
                return QStringLiteral("the face this effect comes from is not known; apply it by hand");
            }
        }
        if (!ctx.caster) {
            return QStringLiteral("nobody controls this effect; apply it by hand");
        }
        EffectStatic entry;
        entry.controllerId = ctx.caster->getPlayerId();
        entry.sourcePlayerId = source->getZone()->getPlayer()->getPlayerId();
        entry.sourceCardId = source->getId();
        entry.statics = spec.statics;
        entry.replacements = spec.replacements;
        entry.triggers = spec.triggers;
        entry.permanent = spec.permanent;
        out.effects.append(std::make_shared<EffectStaticEffect>(ctx.game, entry));
        return {};
    }

    QString checkUndo(Server_Game *, const ResolveUndoStep &) const override
    {
        return {}; // an effect that already ended with the turn leaves nothing to take back
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &) const override
    {
        game->removeEffectStatic(entryOf(step));
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeEffectStaticHandler()
{
    return std::make_shared<EffectStaticHandler>();
}
