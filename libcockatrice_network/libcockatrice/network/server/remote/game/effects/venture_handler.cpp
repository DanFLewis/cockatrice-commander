// Venture: the resolve side. The support side is libcockatrice/rules/effects/venture.cpp.
//
// Venture into the dungeon (309.5, 701.49): with no dungeon in the caster's command zone the caster picks one of the
// dungeon token scripts and enters its first room; otherwise the dungeon's marker moves to the next room (a pick when
// the room branches). A dungeon whose bottom room was already reached is removed and a new one is entered. Entering a
// room puts that room's ability on the stack as a trigger token (rules::kImmediateTriggerOffer) that runs the room's
// SVar. The dungeon is a token in the command zone; its room is the "room" counter (1-based, in K:Dungeon order) and
// its annotation names the room.

#include "../../server_response_containers.h"
#include "../effect_handler.h"
#include "../effect_support.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_mutators.h"
#include "../server_player.h"

#include <QMap>
#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/event_set_card_attr.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/flow_spec.h>
#include <libcockatrice/utility/zone_names.h>
#include <utility>

using effecthandlers::findLivePlayer;

namespace
{

const QString kFamily = QStringLiteral("Venture");
const QString kRoomCounter = QStringLiteral("room");

/// A dungeon token script: its rooms (SVar names, in K:Dungeon order), their names and where each leads.
struct DungeonSpec
{
    QString key;
    QString name;
    QStringList rooms;
    QMap<QString, QString> roomNames;
    QMap<QString, QStringList> nextRooms;
};

/// Parses the dungeon token script @p key. False when it is not a dungeon, or one that can't be ventured into
/// (Undercity is entered only through "venture into Undercity").
bool parseDungeon(const rules::CardScriptLibrary &library, const QString &key, DungeonSpec &out)
{
    const auto script = library.findToken(key);
    if (!script || script->faces.isEmpty()) {
        return false;
    }
    const rules::CardFace &face = script->faces.first();
    if (!face.types.split(' ', Qt::SkipEmptyParts).contains(QStringLiteral("Dungeon"))) {
        return false;
    }
    QString list;
    for (QString keyword : face.keywords) {
        if (keyword.startsWith(QLatin1String("K:"))) {
            keyword = keyword.mid(2);
        }
        if (keyword.startsWith(QLatin1String("Dungeon:"))) {
            list = keyword.mid(8);
        } else if (keyword.contains(QLatin1String("can't enter this dungeon"))) {
            return false;
        }
    }
    DungeonSpec spec;
    spec.key = key;
    spec.name = face.name;
    for (const QString &raw : list.split(',', Qt::SkipEmptyParts)) {
        const QString room = raw.trimmed();
        if (!face.svars.contains(room)) {
            return false;
        }
        const rules::ScriptAbility ability = rules::ScriptAbility::parse(face.svars.value(room));
        spec.rooms.append(room);
        const QString roomName = ability.param(QStringLiteral("RoomName")).trimmed();
        spec.roomNames.insert(room, roomName.isEmpty() ? room : roomName);
        QStringList next;
        for (const QString &n : ability.param(QStringLiteral("NextRoom")).split(',', Qt::SkipEmptyParts)) {
            next.append(n.trimmed());
        }
        spec.nextRooms.insert(room, next);
    }
    if (spec.rooms.isEmpty()) {
        return false;
    }
    for (const QStringList &next : std::as_const(spec.nextRooms)) {
        for (const QString &n : next) {
            if (!spec.rooms.contains(n)) {
                return false;
            }
        }
    }
    out = spec;
    return true;
}

QString roomAnnotation(const DungeonSpec &spec, const QString &room)
{
    return QStringLiteral("Room: %1").arg(spec.roomNames.value(room));
}

Server_Card *findCard(Server_CardZone *zone, int id)
{
    if (!zone) {
        return nullptr;
    }
    for (Server_Card *card : zone->getCards()) {
        if (card && card->getId() == id) {
            return card;
        }
    }
    return nullptr;
}

void sendAnnotation(GameEventStorage &ges, int playerId, Server_CardZone *zone, Server_Card *card, const QString &text)
{
    // setCardAttrHelper refuses annotations outside the table and the stack, so the event is sent by hand.
    card->setAnnotation(text);
    Event_SetCardAttr event;
    event.set_zone_name(zone->getName().toStdString());
    event.set_card_id(card->getId());
    event.set_attribute(AttrAnnotation);
    event.set_attr_value(text.toStdString());
    ges.enqueueGameEvent(event, playerId);
}

class VentureEffect : public PlannedEffect
{
public:
    VentureEffect(Server_Player *_caster, DungeonSpec _spec, int _existingId, int _completedId, QString _room)
        : caster(_caster), spec(std::move(_spec)), existingId(_existingId), completedId(_completedId),
          room(std::move(_room))
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        Server_CardZone *command = caster ? caster->getZones().value(ZoneNames::COMMAND) : nullptr;
        Server_CardZone *stack = caster ? caster->getZones().value(ZoneNames::STACK) : nullptr;
        Server_CardZone *grave = caster ? caster->getZones().value(ZoneNames::GRAVE) : nullptr;
        if (!command || !stack || !grave) {
            return;
        }
        const int playerId = caster->getPlayerId();
        ResolveUndoStep step;
        step.kind = ResolveUndoStep::Handler;
        step.handler = kFamily;
        step.playerId = playerId;

        // A completed dungeon leaves the command zone as the next one is entered (309.7 is applied late here).
        if (Server_Card *done = findCard(command, completedId)) {
            const int doneCounter = done->counterIdForType(kRoomCounter);
            step.data.insert(QStringLiteral("doneRoom"), doneCounter >= 0 ? done->getCounter(doneCounter) : 0);
            step.leftBattlefield.append(effectsupport::snapshotCard(done, playerId, playerId));
            effectsupport::moveCards(ges, caster, command, {done}, grave, 0);
        }

        const int roomIndex = int(spec.rooms.indexOf(room)) + 1;
        const QString annotation = roomAnnotation(spec, room);
        Server_Card *dungeon = findCard(command, existingId);
        if (dungeon) {
            step.data.insert(QStringLiteral("dungeon"), dungeon->getId());
            const int counterId = dungeon->counterIdForType(kRoomCounter);
            step.data.insert(QStringLiteral("oldRoom"), counterId >= 0 ? dungeon->getCounter(counterId) : 0);
            step.data.insert(QStringLiteral("oldAnnotation"), dungeon->getAnnotation());
            sendAnnotation(ges, playerId, command, dungeon, annotation);
        } else {
            dungeon = caster->createTokenCard(command, {spec.name, QString()}, int(command->getCards().size()), 0,
                                              annotation, true, ges, false);
            dungeon->setTokenScript(spec.key);
            step.data.insert(QStringLiteral("created"), dungeon->getId());
        }
        mutators::setCardCounterByType(ges, playerId, command, dungeon, kRoomCounter, roomIndex);

        // The room's ability triggers (309.4c): a trigger token whose effect is the room's SVar.
        Server_Card *offer = caster->createTokenCard(
            stack, {spec.name, QString()}, int(stack->getCards().size()), 0,
            QStringLiteral("Room: %1. Resolve it, or move it away to decline.").arg(spec.roomNames.value(room)), true,
            ges, false, QString(), QString(), AbilityTokenMark{nullptr, -1, rules::kImmediateTriggerOffer});
        offer->setTokenScript(spec.key);
        offer->setOfferedTriggerSvar(room);

        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::TRIGGER_OFFERED);
        notice.set_card_id(offer->getId());
        notice.set_card_name(spec.name.toStdString());
        ges.enqueueGameEvent(notice, playerId);

        step.cardId = offer->getId();
        undoSteps.append(step);
    }

private:
    Server_Player *caster;
    DungeonSpec spec;
    int existingId;
    int completedId;
    QString room;
};

class VentureHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("Venture")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        const QString defined = link.param(QStringLiteral("Defined")).trimmed();
        if (!defined.isEmpty() && defined != QLatin1String("You")) {
            return QStringLiteral("venturing for %1 is not automated; venture by hand").arg(defined);
        }
        if (!ctx.caster || !ctx.library) {
            return QStringLiteral("the caster is unavailable");
        }
        Server_CardZone *command = ctx.caster->getZones().value(ZoneNames::COMMAND);
        if (!command || !ctx.caster->getZones().value(ZoneNames::STACK)) {
            return QStringLiteral("this game has no command zone; venture by hand");
        }

        Server_Card *current = nullptr;
        DungeonSpec spec;
        for (Server_Card *card : command->getCards()) {
            if (card && !card->getTokenScript().isEmpty() && parseDungeon(*ctx.library, card->getTokenScript(), spec)) {
                current = card;
                break;
            }
        }

        int completedId = -1;
        if (current) {
            const int counterId = current->counterIdForType(kRoomCounter);
            const int roomIndex = counterId >= 0 ? current->getCounter(counterId) : 0;
            if (roomIndex < 1 || roomIndex > spec.rooms.size()) {
                return QStringLiteral("%1 has no room marker the server can read; venture by hand").arg(spec.name);
            }
            const QStringList next = spec.nextRooms.value(spec.rooms.at(roomIndex - 1));
            if (next.size() == 1) {
                out.effects.append(
                    std::make_shared<VentureEffect>(ctx.caster, spec, current->getId(), -1, next.first()));
                return {};
            }
            if (next.size() > 1) {
                PromptSpec prompt;
                prompt.kind = PromptSpec::PickMode;
                prompt.min = 1;
                prompt.max = 1;
                prompt.text = QStringLiteral("Venture: choose the next room of %1").arg(spec.name);
                for (const QString &room : next) {
                    PromptOption o;
                    o.key = room;
                    o.label = spec.roomNames.value(room);
                    prompt.options.append(o);
                }
                QStringList keys;
                if (!ctx.ask(prompt, keys)) {
                    return {};
                }
                if (keys.size() != 1 || !next.contains(keys.first())) {
                    return QStringLiteral("that room is not one of the choices");
                }
                out.effects.append(
                    std::make_shared<VentureEffect>(ctx.caster, spec, current->getId(), -1, keys.first()));
                return {};
            }
            // The bottom room was reached: the dungeon is completed and a new one is entered.
            completedId = current->getId();
        }

        QList<DungeonSpec> dungeons;
        QStringList keysList = ctx.library->tokenKeysWithType(QStringLiteral("Dungeon"));
        keysList.sort();
        for (const QString &key : keysList) {
            DungeonSpec d;
            if (parseDungeon(*ctx.library, key, d)) {
                dungeons.append(d);
            }
        }
        if (dungeons.isEmpty()) {
            return QStringLiteral("no dungeon scripts are available; venture by hand");
        }
        int chosen = 0;
        if (dungeons.size() > 1) {
            PromptSpec prompt;
            prompt.kind = PromptSpec::PickMode;
            prompt.min = 1;
            prompt.max = 1;
            prompt.text = QStringLiteral("Venture into the dungeon: choose a dungeon");
            for (const DungeonSpec &d : dungeons) {
                PromptOption o;
                o.key = d.key;
                o.label = d.name;
                prompt.options.append(o);
            }
            QStringList keys;
            if (!ctx.ask(prompt, keys)) {
                return {};
            }
            chosen = -1;
            for (int i = 0; i < dungeons.size(); ++i) {
                if (keys.size() == 1 && dungeons.at(i).key == keys.first()) {
                    chosen = i;
                }
            }
            if (chosen < 0) {
                return QStringLiteral("that dungeon is not one of the choices");
            }
        }
        const DungeonSpec &entered = dungeons.at(chosen);
        out.effects.append(
            std::make_shared<VentureEffect>(ctx.caster, entered, -1, completedId, entered.rooms.first()));
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        if (!p || !p->getZones().value(ZoneNames::STACK) || !p->getZones().value(ZoneNames::COMMAND)) {
            return QStringLiteral("the player who ventured is no longer in the game");
        }
        if (step.data.contains(QStringLiteral("dungeon")) &&
            !findCard(p->getZones().value(ZoneNames::COMMAND), step.data.value(QStringLiteral("dungeon")).toInt())) {
            return QStringLiteral("the dungeon has left the command zone");
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges) const override
    {
        effectsupport::withdrawOffers(game, {{step.playerId, step.cardId}}, ges);
        Server_Player *p = findLivePlayer(game, step.playerId);
        if (!p) {
            return;
        }
        Server_CardZone *command = p->getZones().value(ZoneNames::COMMAND);
        Server_CardZone *grave = p->getZones().value(ZoneNames::GRAVE);
        if (!command || !grave) {
            return;
        }
        if (step.data.contains(QStringLiteral("created"))) {
            if (Server_Card *made = findCard(command, step.data.value(QStringLiteral("created")).toInt())) {
                effectsupport::moveCards(ges, p, command, {made}, grave, 0);
            }
        }
        if (step.data.contains(QStringLiteral("dungeon"))) {
            if (Server_Card *dungeon = findCard(command, step.data.value(QStringLiteral("dungeon")).toInt())) {
                mutators::setCardCounterByType(ges, step.playerId, command, dungeon, kRoomCounter,
                                               step.data.value(QStringLiteral("oldRoom")).toInt());
                sendAnnotation(ges, step.playerId, command, dungeon,
                               step.data.value(QStringLiteral("oldAnnotation")).toString());
            }
        }
        for (const ResolveSnapshotCard &snap : step.leftBattlefield) {
            Server_Card *back = effectsupport::recreateToken(p, QString::fromLatin1(ZoneNames::COMMAND), snap, ges);
            if (back && step.data.contains(QStringLiteral("doneRoom"))) {
                mutators::setCardCounterByType(ges, step.playerId, command, back, kRoomCounter,
                                               step.data.value(QStringLiteral("doneRoom")).toInt());
            }
        }
    }
};

} // namespace

namespace effecthandlers
{

std::shared_ptr<const EffectHandler> makeVentureHandler()
{
    return std::make_shared<VentureHandler>();
}

} // namespace effecthandlers
