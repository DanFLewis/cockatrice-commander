// SetState (Transform and Flip): the resolve side. The support side is libcockatrice/rules/effects/set_state.cpp.
// A transform or flip sets the permanent's AttrActiveFace to the other face of its own script, the same thing the
// flip button does by hand. Generic over every card: it reads the script's faces and never a card name.

#include "../defined_resolver.h"
#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/defined_spec.h>
#include <libcockatrice/rules/set_state_spec.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("SetState");

/// Shows the other face of the permanent. The face is worked out when this runs, so two links that name the same
/// permanent turn it twice. Undo restores the face that was up, and is refused once the face has changed again.
class SetStateEffect : public PlannedEffect
{
public:
    SetStateEffect(Server_AbstractPlayer *_controller, Server_Card *_card, QStringList _faceNames, bool _flip)
        : controller(_controller), card(_card), faceNames(std::move(_faceNames)), flip(_flip)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        Server_CardZone *table = controller->getZones().value(ZoneNames::TABLE);
        if (!table || table->getCard(card->getId()) != card || card->getFaceDown()) {
            return;
        }
        int current = faceNames.indexOf(card->getActiveFace());
        if (current < 0) {
            current = qMax(0, int(faceNames.indexOf(card->getName())));
        }
        if (flip && current == 1) {
            return; // a flipped card stays flipped
        }
        const QString next = faceNames.at(1 - current);
        const QString faceBefore = card->getActiveFace();
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        undoStep.playerId = controller->getPlayerId();
        undoStep.cardId = card->getId();
        undoStep.data.insert(QStringLiteral("before"), card->getActiveFace());
        undoStep.data.insert(QStringLiteral("after"), next);
        if (controller->setCardAttrHelper(ges, undoStep.playerId, ZoneNames::TABLE, undoStep.cardId, AttrActiveFace,
                                          next) == Response::RespOk) {
            undoSteps.append(undoStep);
            if (!flip) {
                controller->getGame()->noteTransformed(card, faceBefore);
            }
        }
    }

private:
    Server_AbstractPlayer *controller;
    Server_Card *card;
    QStringList faceNames;
    bool flip;
};

class SetStateHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("SetState")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        rules::SetStateSpec spec;
        const bool parsed = rules::SetStateSpec::parseAbility(nullptr, link, spec);
        // The resolver has already measured a ConditionCheckSVar$ gate; a link that reaches here passed it.
        spec.reasons.removeAll(QStringLiteral("condition:CheckSVar"));
        if (!parsed || !spec.isSupported() ||
            (spec.mode != rules::SetStateSpec::Transform && spec.mode != rules::SetStateSpec::Flip)) {
            return QStringLiteral("this change of state is done by hand");
        }
        QList<EffectTarget> subjects;
        if (spec.target == rules::SetStateSpec::Other ||
            (spec.target == rules::SetStateSpec::Targeted && spec.validTgts.isEmpty())) {
            // TARGETS-NONE-2: Defined$ Targeted / Enchanted / Equipped / Remembered, read by the shared resolver.
            if (const QString reason = definedresolver::resolveCards(rules::DefinedSpec::parse(spec.defined), ctx,
                                                                      ZoneNames::TABLE, subjects);
                !reason.isEmpty()) {
                return reason;
            }
            if (subjects.isEmpty()) {
                return {}; // nothing remembered: nothing to turn over
            }
        } else if (spec.target == rules::SetStateSpec::Targeted) {
            if (!ctx.targeted || !ctx.targetCard || ctx.targetZone != ZoneNames::TABLE) {
                return QStringLiteral("this effect needs a permanent as its target");
            }
            subjects.append({nullptr, ctx.targetCard, ctx.targetController});
        } else {
            Server_Card *self = ctx.sourcePermanent;
            if (!self || !self->getZone() || self->getZone()->getName() != ZoneNames::TABLE) {
                return QStringLiteral("the permanent to turn over is not on the battlefield; do it by hand");
            }
            subjects.append({nullptr, self, qobject_cast<Server_Player *>(self->getZone()->getPlayer())});
        }
        QList<std::shared_ptr<PlannedEffect>> planned;
        for (const EffectTarget &subject : subjects) {
            Server_Card *card = subject.card;
            Server_AbstractPlayer *controller = subject.controller;
            if (!controller || (ctx.isLeaving && ctx.isLeaving(card))) {
                return QStringLiteral("%1 is leaving the battlefield; turn it over by hand").arg(nameOf(card));
            }
            if (card->getFaceDown() || card->getDestroyOnZoneChange() || !card->getTokenScript().isEmpty() ||
                card->isOfferedTrigger()) {
                return QStringLiteral("%1 is face down, a token or a copy; turn it over by hand").arg(nameOf(card));
            }
            const auto lookup = ctx.library->find(card->getName());
            if (!lookup) {
                return QStringLiteral("no card script for %1").arg(nameOf(card));
            }
            const rules::FaceLayout layout = rules::FaceLayout::of(*lookup.script);
            const bool flip = spec.mode == rules::SetStateSpec::Flip;
            if (flip ? !layout.flip : !layout.doubleFaced) {
                return QStringLiteral("%1 has no other face to turn to; do it by hand").arg(nameOf(card));
            }
            planned.append(std::make_shared<SetStateEffect>(controller, card, layout.faceNames, flip));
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
            return QStringLiteral("a transformed permanent is no longer on the battlefield");
        }
        if (permanent->getActiveFace() != step.data.value(QStringLiteral("after")).toString()) {
            return QStringLiteral("%1 has been turned over since the resolve").arg(nameOf(permanent));
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        p->setCardAttrHelper(ges, step.playerId, ZoneNames::TABLE, step.cardId, AttrActiveFace,
                             step.data.value(QStringLiteral("before")).toString());
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeSetStateHandler()
{
    return std::make_shared<SetStateHandler>();
}
