#include "server_trigger_offers.h"

#include "../server.h"
#include "../server_room.h"
#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"
#include "server_rules_support.h"

#include <QSet>
#include <algorithm>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/utility/zone_names.h>

namespace
{

struct Candidate
{
    int event;
    int trigger;
    int rank; ///< seat distance from the active player
    Server_Player *controller;
};

} // namespace

void offerTriggers(Server_Game *game, const QList<TriggerEvent> &events, GameEventStorage &ges)
{
    if (events.isEmpty() || !game->getAutomateCardEffects()) {
        return;
    }
    Server_Room *room = game->getRoom();
    const rules::CardScriptLibrary *library = room ? room->getServer()->getCardScriptLibrary() : nullptr;
    if (!library) {
        return;
    }

    const QList<int> &seats = game->getSeatOrder();
    const int active = seats.indexOf(game->getActivePlayer());
    auto rankOf = [&](int playerId) -> int {
        const int seat = seats.indexOf(playerId);
        if (seat < 0 || active < 0) {
            return 0;
        }
        return int((seat - active + seats.size()) % seats.size());
    };

    QList<Candidate> candidates;
    for (int e = 0; e < events.size(); ++e) {
        const TriggerEvent &event = events[e];
        auto *card = qobject_cast<Server_Card *>(event.subject.data());
        Server_Player *controller = nullptr;
        if (event.kind == rules::TriggerSpec::Event::Entered) {
            // Still on its mover's battlefield, face up, and not itself an offer.
            Server_CardZone *table = card ? card->getZone() : nullptr;
            controller = table ? qobject_cast<Server_Player *>(table->getPlayer()) : nullptr;
            if (!controller || table->getName() != QLatin1String(ZoneNames::TABLE) || card->getFaceDown() ||
                card->isOfferedTrigger()) {
                continue;
            }
        } else if (event.kind == rules::TriggerSpec::Event::Dies) {
            // The card has already left; what it was is in the event.
            controller = qobject_cast<Server_Player *>(game->getPlayers().value(event.controllerId));
            if (event.faceDown) {
                continue;
            }
        } else {
            continue;
        }
        if (!controller || controller->getConceded()) {
            continue;
        }
        auto lookup = library->find(event.name);
        if (lookup && !event.activeFace.isEmpty()) {
            for (int f = 0; f < lookup.script->faces.size(); ++f) {
                if (lookup.script->faces[f].name == event.activeFace) {
                    lookup.face = f;
                    break;
                }
            }
        }
        if (!lookup || lookup.face < 0) {
            continue; // no script, or a split card, where the server doesn't know which half it was
        }
        const rules::CardFace &face = lookup.script->faces[lookup.face];
        const rules::FaceSupport support = rules::checkSupport(face);
        if (support.vetoed || !controller->getZones().value(ZoneNames::STACK)) {
            continue;
        }
        for (int i = 0; i < face.triggers.size(); ++i) {
            const QString source = QStringLiteral("T:%1").arg(i);
            bool supported = false;
            for (const rules::AbilitySupport &a : support.abilities) {
                supported = supported || (a.source == source && a.supported);
            }
            if (supported && rules::TriggerSpec::parse(face.triggers[i]).matches(event.kind)) {
                candidates.append({e, i, rankOf(controller->getPlayerId()), controller});
            }
        }
    }
    // Every offer, enters triggers included, goes through this APNAP ordering and the flood caps below. Intended.
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate &a, const Candidate &b) { return a.rank < b.rank; });

    const int capPerCommand = room->getServer()->getTriggerOfferCapPerCommand();
    const int capPerPlayer = room->getServer()->getTriggerOfferCapPerPlayer();
    int created = 0, omitted = 0;
    Server_Player *firstCapped = nullptr;
    for (const Candidate &c : candidates) {
        const TriggerEvent &event = events[c.event];
        Server_CardZone *stack = c.controller->getZones().value(ZoneNames::STACK);
        int pending = 0;
        for (const Server_Card *card : stack->getCards()) {
            pending += card->isOfferedTrigger() ? 1 : 0;
        }
        if (created >= capPerCommand || pending >= capPerPlayer) {
            ++omitted;
            firstCapped = firstCapped ? firstCapped : c.controller;
            continue;
        }
        const bool dies = event.kind == rules::TriggerSpec::Event::Dies;
        Server_Card *offer = c.controller->createTokenCard(
            stack, {event.name, event.providerId}, stack->getCards().size(), 0,
            dies ? QStringLiteral("Trigger: when this dies. Resolve to run it, or move it away to decline.")
                 : QStringLiteral("Trigger: when this enters. Resolve to run it, or move it away to decline."),
            true, ges);
        // A card that died is no longer a permanent to act on; the resolver finds its face by the token's name.
        offer->setOfferedTrigger(c.trigger, dies ? nullptr : qobject_cast<Server_Card *>(event.subject.data()));
        ++created;
        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::TRIGGER_OFFERED);
        notice.set_card_id(offer->getId());
        notice.set_card_name(event.name.toStdString());
        ges.enqueueGameEvent(notice, c.controller->getPlayerId());
    }
    if (omitted > 0) {
        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::TRIGGER_FLOOD_CAPPED);
        notice.set_value(omitted);
        notice.set_reason(QStringLiteral("%1 additional triggers omitted; resolve manually").arg(omitted).toStdString());
        ges.enqueueGameEvent(notice, firstCapped->getPlayerId());
    }
}
