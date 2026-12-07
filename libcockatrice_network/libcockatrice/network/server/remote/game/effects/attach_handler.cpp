// Attach: the resolve side for an Aura spell. The support side is libcockatrice/rules/effects/attach.cpp.
// Resolving an Aura puts it on the battlefield attached to its one target, which is the card's own parent link
// (the same thing dragging it there by hand does).

#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_keyword_statics.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include "server_response_containers.h"
#include "../server_mutators.h"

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
        if (mutators::moveCard(caster, ges, stack, {&move}, table, 0, kAutoTableRow) != Response::RespOk) {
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

/// An activated `AB$ Attach` (Equip included): attaches the source permanent to the chosen permanent. Undo puts it
/// back on the host it had (or detaches it) and is refused once either card has left the battlefield.
class EquipEffect : public PlannedEffect
{
public:
    EquipEffect(Server_Player *_controller, Server_Card *_source, Server_Card *_host, Server_Player *_hostController)
        : controller(_controller), source(_source), host(_host), hostController(_hostController)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        Server_CardZone *table = controller->getZones().value(ZoneNames::TABLE);
        Server_CardZone *hostTable = hostController->getZones().value(ZoneNames::TABLE);
        if (!table || !hostTable || table->getCard(source->getId()) != source ||
            hostTable->getCard(host->getId()) != host || source->getParentCard() == host) {
            return; // the board moved on, or it is already attached there: nothing to do
        }
        const Server_Card *before = source->getParentCard();
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        undoStep.playerId = controller->getPlayerId();
        undoStep.cardId = source->getId();
        undoStep.data.insert(QStringLiteral("mode"), QStringLiteral("equip"));
        undoStep.data.insert(QStringLiteral("hostPlayer"), hostController->getPlayerId());
        undoStep.data.insert(QStringLiteral("hostCard"), host->getId());
        if (before && before->getZone() && before->getZone()->getPlayer()) {
            undoStep.data.insert(QStringLiteral("beforePlayer"), before->getZone()->getPlayer()->getPlayerId());
            undoStep.data.insert(QStringLiteral("beforeCard"), before->getId());
        }

        Command_AttachCard cmd;
        cmd.set_start_zone(ZoneNames::TABLE);
        cmd.set_card_id(source->getId());
        cmd.set_target_player_id(hostController->getPlayerId());
        cmd.set_target_zone(ZoneNames::TABLE);
        cmd.set_target_card_id(host->getId());
        ResponseContainer rc(0);
        if (controller->cmdAttachCard(cmd, rc, ges) != Response::RespOk) {
            return; // stays where it was for the players to attach by hand
        }
        undoSteps.append(undoStep);
        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::AURA_ATTACHED);
        notice.set_card_id(source->getId());
        notice.set_card_name(nameOf(source).toStdString());
        notice.set_value(host->getId());
        notice.set_reason(nameOf(host).toStdString());
        ges.enqueueGameEvent(notice, controller->getPlayerId());
    }

private:
    Server_Player *controller;
    Server_Card *source;
    Server_Card *host;
    Server_Player *hostController;
};

/// KW-PROTECTION: protection from the attaching Aura or Equipment stops it enchanting or equipping the permanent.
QString protectionRefusal(const rules::CardScriptLibrary &library, const Server_Card *host, const Server_Card *attacher)
{
    switch (protectedFrom(library, host, attacher)) {
        case rules::Match::Yes:
            return QStringLiteral("%1 has protection from %2 and can't be enchanted or equipped by it")
                .arg(nameOf(host), nameOf(attacher));
        case rules::Match::Unknown:
            return QStringLiteral("%1 has protection that isn't checked; attach %2 by hand").arg(nameOf(host), nameOf(attacher));
        case rules::Match::No:
            break;
    }
    return {};
}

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
        if (ctx.sourcePermanent) {
            Server_Card *source = ctx.sourcePermanent;
            Server_CardZone *sourceZone = source->getZone();
            if (!sourceZone || sourceZone->getName() != QLatin1String(ZoneNames::TABLE) ||
                sourceZone->getPlayer() != ctx.caster) {
                return QStringLiteral("only a permanent you control can be attached by the server");
            }
            if (source->getDestroyOnZoneChange() || source->getFaceDown()) {
                return QStringLiteral("a copy or face-down permanent is attached by hand");
            }
            if (!ctx.targeted || !ctx.targetCard) {
                return QStringLiteral("this ability needs a permanent as its target");
            }
            if (ctx.targetCard == source || ctx.targetCard->getParentCard() || !ctx.targetController ||
                ctx.targetCard->getZone() != ctx.targetController->getZones().value(ZoneNames::TABLE)) {
                return QStringLiteral("%1 can't be attached to by the server; attach it by hand")
                    .arg(nameOf(ctx.targetCard));
            }
            if (const QString protection = protectionRefusal(*ctx.library, ctx.targetCard, source); !protection.isEmpty()) {
                return protection;
            }
            out.effects.append(std::make_shared<EquipEffect>(ctx.caster, source, ctx.targetCard, ctx.targetController));
            Q_UNUSED(link);
            return {};
        }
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
        if (const QString protection = protectionRefusal(*ctx.library, ctx.targetCard, aura); !protection.isEmpty()) {
            return protection;
        }
        out.effects.append(std::make_shared<AttachEffect>(ctx.game, ctx.caster, aura, ctx.targetCard, ctx.targetController));
        out.placesSpell = true;
        Q_UNUSED(link);
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        if (step.data.value(QStringLiteral("mode")).toString() == QLatin1String("equip")) {
            Server_Player *owner = findLivePlayer(game, step.playerId);
            Server_CardZone *ownTable = owner ? owner->getZones().value(ZoneNames::TABLE) : nullptr;
            Server_Card *source = ownTable ? ownTable->getCard(step.cardId) : nullptr;
            if (!source) {
                return QStringLiteral("the attached permanent is no longer on the battlefield");
            }
            Server_Player *hostOwner = findLivePlayer(game, step.data.value(QStringLiteral("hostPlayer")).toInt());
            Server_CardZone *hostTable = hostOwner ? hostOwner->getZones().value(ZoneNames::TABLE) : nullptr;
            Server_Card *host = hostTable ? hostTable->getCard(step.data.value(QStringLiteral("hostCard")).toInt()) : nullptr;
            if (!host || source->getParentCard() != host) {
                return QStringLiteral("the permanent is no longer attached where the ability put it");
            }
            if (step.data.contains(QStringLiteral("beforeCard"))) {
                Server_Player *beforeOwner = findLivePlayer(game, step.data.value(QStringLiteral("beforePlayer")).toInt());
                Server_CardZone *beforeTable = beforeOwner ? beforeOwner->getZones().value(ZoneNames::TABLE) : nullptr;
                if (!beforeTable || !beforeTable->getCard(step.data.value(QStringLiteral("beforeCard")).toInt())) {
                    return QStringLiteral("the permanent it was attached to before is gone");
                }
            }
            return {};
        }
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
        if (step.data.value(QStringLiteral("mode")).toString() == QLatin1String("equip")) {
            Server_Player *owner = findLivePlayer(game, step.playerId);
            Command_AttachCard cmd;
            cmd.set_start_zone(ZoneNames::TABLE);
            cmd.set_card_id(step.cardId);
            if (step.data.contains(QStringLiteral("beforeCard"))) {
                cmd.set_target_player_id(step.data.value(QStringLiteral("beforePlayer")).toInt());
                cmd.set_target_zone(ZoneNames::TABLE);
                cmd.set_target_card_id(step.data.value(QStringLiteral("beforeCard")).toInt());
            }
            ResponseContainer rc(0);
            owner->cmdAttachCard(cmd, rc, ges);
            return;
        }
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
        mutators::moveCard(p, ges, table, {&back}, stack, stackPos, 0, false);
        game->setStackSlot(step.playerId, step.cardId, step.data.value(QStringLiteral("globalIndex")).toInt());
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeAttachHandler()
{
    return std::make_shared<AttachHandler>();
}
