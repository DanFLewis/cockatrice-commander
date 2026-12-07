// AlterAttribute (Suspected): the resolve side. The support side is libcockatrice/rules/effects/alter_attribute.cpp.
//
// A suspected permanent has menace and can't block (CR 701.60). The state is Server_Card's `suspected` flag: cleared
// when the permanent leaves the battlefield, sent to clients as ServerInfo_Card.suspected (so a reconnect keeps it),
// captured by undo snapshots, and read by combat (menace in combatKeywordsOf, can't-block in the block command).
// Generic over every card: it reads the link's `Defined$` / `ValidTgts$` and never a card name.

#include "../defined_resolver.h"
#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_player.h"

#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/defined_spec.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("AlterAttribute");

/// Makes one permanent suspected. Nothing changes (and nothing is undone) for one that already is.
class SuspectEffect : public PlannedEffect
{
public:
    SuspectEffect(Server_AbstractPlayer *_controller, Server_Card *_card) : controller(_controller), card(_card)
    {
    }

    void execute(GameEventStorage &, QList<ResolveUndoStep> &undoSteps) override
    {
        Server_CardZone *table = controller->getZones().value(ZoneNames::TABLE);
        if (!table || table->getCard(card->getId()) != card || card->isSuspected()) {
            return;
        }
        card->setSuspected(true);
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        undoStep.playerId = controller->getPlayerId();
        undoStep.cardId = card->getId();
        undoSteps.append(undoStep);
    }

private:
    Server_AbstractPlayer *controller;
    Server_Card *card;
};

class AlterAttributeHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("AlterAttribute")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        if (link.param(QStringLiteral("Attributes")).trimmed() != QLatin1String("Suspected") ||
            link.has(QStringLiteral("Activate"))) {
            return QStringLiteral("this change is done by hand");
        }
        QList<EffectTarget> subjects;
        if (link.has(QStringLiteral("ValidTgts"))) {
            if (!ctx.targeted || !ctx.targetCard) {
                if (link.param(QStringLiteral("TargetMin")).trimmed() == QLatin1String("0")) {
                    return {}; // "up to one target" with none chosen
                }
                return QStringLiteral("this effect needs a permanent as its target");
            }
            if (ctx.targetZone != ZoneNames::TABLE) {
                return QStringLiteral("this effect needs a permanent as its target");
            }
            subjects.append({nullptr, ctx.targetCard, ctx.targetController});
        } else {
            const QString defined = link.has(QStringLiteral("Defined")) ? link.param(QStringLiteral("Defined"))
                                                                          : QStringLiteral("Self");
            if (const QString reason = definedresolver::resolveCards(rules::DefinedSpec::parse(defined), ctx,
                                                                      ZoneNames::TABLE, subjects);
                !reason.isEmpty()) {
                return reason;
            }
        }
        QList<std::shared_ptr<PlannedEffect>> planned;
        for (const EffectTarget &subject : subjects) {
            Server_Card *card = subject.card;
            Server_AbstractPlayer *controller = subject.controller;
            if (!card || !controller || (ctx.isLeaving && ctx.isLeaving(card))) {
                return QStringLiteral("%1 is leaving the battlefield; suspect it by hand").arg(nameOf(card));
            }
            planned.append(std::make_shared<SuspectEffect>(controller, card));
        }
        for (const auto &effect : planned) {
            out.effects.append(effect);
        }
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
        const Server_Card *permanent = table ? table->getCard(step.cardId) : nullptr;
        if (!permanent) {
            return QStringLiteral("a suspected permanent is no longer on the battlefield");
        }
        if (!permanent->isSuspected()) {
            return QStringLiteral("%1 is no longer suspected").arg(nameOf(permanent));
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
        if (Server_Card *permanent = table ? table->getCard(step.cardId) : nullptr) {
            permanent->setSuspected(false);
        }
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeAlterAttributeHandler()
{
    return std::make_shared<AlterAttributeHandler>();
}
