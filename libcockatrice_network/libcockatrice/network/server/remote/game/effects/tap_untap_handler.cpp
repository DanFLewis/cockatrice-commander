// Tap and Untap: the resolve side. The support side is libcockatrice/rules/effects/tap_untap.cpp.

#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"

#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("TapUntap");

/// Taps or untaps one permanent. Undo records its state before, and is refused once it has changed again.
class TapEffect : public PlannedEffect
{
public:
    TapEffect(Server_Card *_card, Server_Player *_controller, bool _tap)
        : card(_card), controller(_controller), tap(_tap)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        if (card->getTapped() == tap) {
            return; // already as asked: nothing to change or undo
        }
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        undoStep.playerId = controller->getPlayerId();
        undoStep.cardId = card->getId();
        undoStep.tappedBefore = card->getTapped();
        controller->setCardAttrHelper(ges, undoStep.playerId, ZoneNames::TABLE, undoStep.cardId, AttrTapped,
                                      tap ? QStringLiteral("1") : QStringLiteral("0"));
        if (!tap && !card->getTapped() && !card->getFaceDown() && !card->isOfferedTrigger()) {
            controller->getGame()->noteCardEvent(rules::TriggerSpec::Event::Untaps, card);
        }
        undoSteps.append(undoStep);
    }

private:
    Server_Card *card;
    Server_Player *controller;
    bool tap;
};

class TapUntapHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("Tap"), QStringLiteral("Untap")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        if (!ctx.targeted) {
            return QStringLiteral("%1 is not resolved by the server yet").arg(link.api);
        }
        if (!ctx.targetCard) {
            return QStringLiteral("this spell targets a card, not a player");
        }
        const bool tap = link.api == QLatin1String("Tap");
        if (ctx.targets.isEmpty()) {
            out.effects.append(std::make_shared<TapEffect>(ctx.targetCard, ctx.targetController, tap));
            return {};
        }
        for (const EffectTarget &each : ctx.targets) {
            if (!each.card) {
                return QStringLiteral("this spell targets a card, not a player");
            }
            out.effects.append(std::make_shared<TapEffect>(each.card, each.controller, tap));
        }
        return {};
    }

    bool multipleTargets() const override
    {
        return true;
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
        const Server_Card *permanent = table ? table->getCard(step.cardId) : nullptr;
        if (!permanent) {
            return QStringLiteral("a tapped or untapped permanent is no longer on the battlefield");
        }
        if (permanent->getTapped() == step.tappedBefore) {
            return QStringLiteral("%1 has been tapped or untapped since the resolve").arg(nameOf(permanent));
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        p->setCardAttrHelper(ges, step.playerId, ZoneNames::TABLE, step.cardId, AttrTapped,
                             step.tappedBefore ? QStringLiteral("1") : QStringLiteral("0"));
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeTapUntapHandler()
{
    return std::make_shared<TapUntapHandler>();
}
