// Attach: the resolve side for an Aura spell. The support side is libcockatrice/rules/effects/attach.cpp.
// Resolving an Aura puts it on the battlefield attached to its one target, which is the card's own parent link
// (the same thing dragging it there by hand does).

#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include "server_response_containers.h"

#include <libcockatrice/protocol/pb/command_attach_card.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/rules/attach_spec.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("Attach");

/// Moves the Aura from the stack to the battlefield and attaches it. Undo detaches it and puts it back on the
/// stack where it was, and is refused once the Aura or its host has left the battlefield.
class AttachEffect : public PlannedEffect
{
public:
    AttachEffect(Server_Game *_game, Server_Player *_caster, Server_Card *_aura, Server_Card *_host, Server_Player *_hostController)
        : game(_game), caster(_caster), aura(_aura), host(_host), hostController(_hostController)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        Server_CardZone *stack = caster->getZones().value(ZoneNames::STACK);
        Server_CardZone *table = caster->getZones().value(ZoneNames::TABLE);
        Server_CardZone *hostTable = hostController->getZones().value(ZoneNames::TABLE);
        if (!stack || !table || !hostTable || stack->getCard(aura->getId()) != aura ||
            hostTable->getCard(host->getId()) != host) {
            return;
        }
        const int auraId = aura->getId();
        const int stackIndex = qMax(0, int(stack->getCards().indexOf(aura)));
        const int globalIndex = game->globalStackIndexOf(caster->getPlayerId(), auraId);

        CardToMove move;
        move.set_card_id(auraId);
        if (caster->moveCard(ges, stack, {&move}, table, 0, 0) != Response::RespOk) {
            return;
        }
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        undoStep.playerId = caster->getPlayerId();
        undoStep.cardId = auraId;
        undoStep.data.insert(QStringLiteral("hostPlayer"), hostController->getPlayerId());
        undoStep.data.insert(QStringLiteral("hostCard"), host->getId());
        undoStep.data.insert(QStringLiteral("stackIndex"), stackIndex);
        undoStep.data.insert(QStringLiteral("globalIndex"), globalIndex);
        undoSteps.append(undoStep);

        Command_AttachCard cmd;
        cmd.set_start_zone(ZoneNames::TABLE);
        cmd.set_card_id(auraId);
        cmd.set_target_player_id(hostController->getPlayerId());
        cmd.set_target_zone(ZoneNames::TABLE);
        cmd.set_target_card_id(host->getId());
        ResponseContainer rc(0);
        if (caster->cmdAttachCard(cmd, rc, ges) != Response::RespOk) {
            return; // stays on the battlefield for the players to attach by hand
        }
        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::AURA_ATTACHED);
        notice.set_card_id(auraId);
        notice.set_card_name(nameOf(aura).toStdString());
        notice.set_value(host->getId());
        notice.set_reason(nameOf(host).toStdString());
        ges.enqueueGameEvent(notice, caster->getPlayerId());
    }

private:
    Server_Game *game;
    Server_Player *caster;
    Server_Card *aura;
    Server_Card *host;
    Server_Player *hostController;
};

class AttachHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("Attach")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        Server_Card *aura = ctx.spell;
        Server_CardZone *stack = ctx.caster->getZones().value(ZoneNames::STACK);
        if (ctx.sourcePermanent || !aura || !stack || stack->getCard(aura->getId()) != aura) {
            return QStringLiteral("only an Aura spell on the stack can be attached by the server");
        }
        if (aura->getDestroyOnZoneChange() || aura->getFaceDown()) {
            return QStringLiteral("a copy or face-down Aura is attached by hand");
        }
        if (!ctx.targeted || !ctx.targetCard) {
            return QStringLiteral("this Aura needs a permanent as its target");
        }
        const rules::CardFace *face = serverrules::faceOf(*ctx.library, aura);
        if (!face) {
            return QStringLiteral("no card script for this Aura");
        }
        const rules::AttachSpec spec = rules::AttachSpec::parse(*face);
        if (spec.enchants.isEmpty() || spec.enchants.first().playerTarget || !spec.enchants.first().isSupported()) {
            return QStringLiteral("this is not an Aura the server understands");
        }
        if (ctx.targetCard == aura || ctx.targetCard->getParentCard()) {
            return QStringLiteral("%1 can't be enchanted by the server; attach it by hand").arg(nameOf(ctx.targetCard));
        }
        out.effects.append(std::make_shared<AttachEffect>(ctx.game, ctx.caster, aura, ctx.targetCard, ctx.targetController));
        out.placesSpell = true;
        Q_UNUSED(link);
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
        if (!table || !table->getCard(step.cardId)) {
            return QStringLiteral("the Aura is no longer on the battlefield");
        }
        Server_Player *hostOwner = findLivePlayer(game, step.data.value(QStringLiteral("hostPlayer")).toInt());
        Server_CardZone *hostTable = hostOwner ? hostOwner->getZones().value(ZoneNames::TABLE) : nullptr;
        if (!hostTable || !hostTable->getCard(step.data.value(QStringLiteral("hostCard")).toInt())) {
            return QStringLiteral("the enchanted permanent is no longer on the battlefield");
        }
        if (!p->getZones().value(ZoneNames::STACK)) {
            return QStringLiteral("%1's zones are unavailable").arg(p->getPlayerName());
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
        Server_CardZone *stack = p->getZones().value(ZoneNames::STACK);
        const Server_Card *aura = table->getCard(step.cardId);
        if (aura->getParentCard()) {
            Command_AttachCard detach;
            detach.set_start_zone(ZoneNames::TABLE);
            detach.set_card_id(step.cardId);
            ResponseContainer rc(0);
            p->cmdAttachCard(detach, rc, ges);
        }
        CardToMove back;
        back.set_card_id(step.cardId);
        const int stackPos = qMin(step.data.value(QStringLiteral("stackIndex")).toInt(), int(stack->getCards().size()));
        p->moveCard(ges, table, {&back}, stack, stackPos, 0, false);
        game->setStackSlot(step.playerId, step.cardId, step.data.value(QStringLiteral("globalIndex")).toInt());
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeAttachHandler()
{
    return std::make_shared<AttachHandler>();
}
