#include "server_play_permissions.h"

#include "../server.h"
#include "../server_room.h"
#include "server_abstract_player.h"
#include "server_card.h"
#include "server_cardzone.h"
#include "server_effect_statics.h"
#include "server_game.h"
#include "server_granted_abilities.h"
#include "server_player.h"
#include "server_rules_support.h"

#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/protocol/pb/event_player_properties_changed.pb.h>
#include <libcockatrice/protocol/pb/game_commands.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_play_state.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_playerproperties.pb.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/land_play_static.h>
#include <libcockatrice/rules/play_permission_static.h>
#include <libcockatrice/utility/zone_names.h>
#include <optional>

namespace serverrules
{

namespace
{
constexpr int kMaxPermissionsPerPlayer = 200; // bounded output (design principle 8)

const rules::CardScriptLibrary *libraryOf(Server_Game *game)
{
    return game->getRoom() ? game->getRoom()->getServer()->getCardScriptLibrary() : nullptr;
}

QString zoneNameFor(const QString &affectedZone)
{
    if (affectedZone == QLatin1String("Graveyard")) {
        return ZoneNames::GRAVE;
    }
    if (affectedZone == QLatin1String("Exile")) {
        return ZoneNames::EXILE;
    }
    return ZoneNames::DECK;
}

const Server_Card *findCard(Server_Game *game, int playerId, const QString &zone, int cardId)
{
    Server_AbstractPlayer *player = game->getPlayer(playerId);
    Server_CardZone *z = player ? player->getZones().value(zone, nullptr) : nullptr;
    return z ? z->getCard(cardId) : nullptr;
}

/// Where a static's host may sit for the static to apply.
bool hostZoneMatches(const QString &effectZone, const QString &zoneName)
{
    if (effectZone == QLatin1String("All")) {
        return true;
    }
    if (effectZone == QLatin1String("Battlefield")) {
        return zoneName == ZoneNames::TABLE;
    }
    if (effectZone == QLatin1String("Graveyard")) {
        return zoneName == ZoneNames::GRAVE;
    }
    return effectZone == QLatin1String("Exile") && zoneName == ZoneNames::EXILE;
}

void addStaticPermissions(Server_Game *game,
                          const rules::CardScriptLibrary &library,
                          const QList<Server_Player *> &players,
                          int forPlayerId,
                          QList<PlayPermission> &out)
{
    Server_Player *host = nullptr;
    for (Server_Player *p : players) {
        if (p->getPlayerId() == forPlayerId) {
            host = p;
        }
    }
    if (!host) {
        return;
    }
    // A static grants to the controller of its host: the player whose battlefield it is on, else the owner.
    for (const QString &hostZoneName :
         {QString(ZoneNames::TABLE), QString(ZoneNames::GRAVE), QString(ZoneNames::EXILE), QString(ZoneNames::DECK)}) {
        const Server_CardZone *hostZone = host->getZones().value(hostZoneName, nullptr);
        if (!hostZone) {
            continue;
        }
        QList<Server_Card *> hosts = hostZone->getCards();
        if (hostZoneName == ZoneNames::DECK) {
            // Only the top card of a library hosts anything, and only where everyone can see it.
            if (hosts.isEmpty() || !hostZone->getAlwaysRevealTopCard()) {
                continue;
            }
            hosts = {hosts.first()};
        }
        for (const Server_Card *source : hosts) {
            if (source->getFaceDown()) {
                continue;
            }
            const rules::CardFace *face = faceOf(library, source);
            if (!face) {
                continue;
            }
            std::optional<rules::BoardView> board; // built only for a gated static, once per host
            for (const rules::ScriptAbility &ability : face->statics) {
                const rules::PlayPermissionStatic spec = rules::PlayPermissionStatic::parse(ability);
                if (!spec.isSupported() || spec.limit > 0 || !hostZoneMatches(spec.effectZone, hostZoneName)) {
                    continue;
                }
                if (spec.condition.conditional) {
                    // A gated permission lists nothing while the gate fails, and nothing while it can't be told.
                    if (!board) {
                        board = buildBoard(players, library, host, source, anyTypeChangingStatic(players, library));
                    }
                    if (spec.condition.evaluate(spec.condition.measure(*board, face->svars)) != rules::Match::Yes) {
                        continue;
                    }
                }
                const QString zone = zoneNameFor(spec.zone);
                for (Server_Player *owner : players) {
                    const Server_CardZone *z = owner->getZones().value(zone, nullptr);
                    if (!z) {
                        continue;
                    }
                    QList<Server_Card *> candidates = z->getCards();
                    if (spec.zone == QLatin1String("Library")) {
                        if (candidates.isEmpty() || !z->getAlwaysRevealTopCard()) {
                            continue; // the top card is not public: nothing may be said about it
                        }
                        candidates = {candidates.first()};
                    }
                    for (const Server_Card *card : candidates) {
                        if (card->getFaceDown()) {
                            continue;
                        }
                        const bool yours = owner == host;
                        rules::CardFacts facts = factsOf(library, card, yours, card == source, false, source);
                        facts.ownerKnown = true; // in these zones "YouCtrl" and "YouOwn" both mean the owner
                        facts.youOwn = yours;
                        if (spec.affected.matches(facts) != rules::Match::Yes) {
                            continue;
                        }
                        PlayPermission p;
                        p.playerId = forPlayerId;
                        p.cardPlayerId = owner->getPlayerId();
                        p.zone = zone;
                        p.cardId = card->getId();
                        p.sourcePlayerId = host->getPlayerId();
                        p.sourceCardId = source->getId();
                        p.sourceZone = hostZoneName;
                        p.duration = PlayDuration::WhileSource;
                        out.append(p);
                    }
                }
            }
        }
    }
    Q_UNUSED(game);
}

void pruneGrants(Server_Game *game, QList<PlayPermission> &grants, int &lastEpoch)
{
    const int epoch = game->getTurnHistoryEpoch();
    const bool turnBegan = epoch != lastEpoch;
    lastEpoch = epoch;
    // A limited group is spent once one of its cards is cast or played (it is on the stack or the battlefield). A card
    // in two groups spends the first only. A card that leaves any other way takes just its own permission.
    QSet<int> spent;
    QSet<const QObject *> counted;
    for (const PlayPermission &g : grants) {
        const auto *card = qobject_cast<const Server_Card *>(g.card.data());
        if (g.limitGroup > 0 && card && !counted.contains(card) && card->getZone() &&
            (card->getZone()->getName() == ZoneNames::STACK || card->getZone()->getName() == ZoneNames::TABLE)) {
            spent.insert(g.limitGroup);
            counted.insert(card);
        }
    }
    QList<PlayPermission> kept;
    for (PlayPermission g : grants) {
        if (spent.contains(g.limitGroup)) {
            continue;
        }
        if (g.duration == PlayDuration::UntilEndOfYourNextTurn && turnBegan && g.epoch != epoch) {
            if (g.started) {
                continue; // the permitted player's turn that began after the grant has ended
            }
            g.started = game->getActivePlayer() == g.playerId;
        }
        if (g.duration == PlayDuration::ThisTurn && g.epoch != epoch) {
            continue;
        }
        if (g.duration == PlayDuration::UntilYourNextTurn && turnBegan && g.epoch != epoch &&
            game->getActivePlayer() == g.playerId) {
            continue;
        }
        if (!findCard(game, g.cardPlayerId, g.zone, g.cardId)) {
            continue; // the card left the zone: the permission went with it
        }
        if (g.duration == PlayDuration::WhileSource && g.sourceCardId >= 0 &&
            !findCard(game, g.sourcePlayerId, g.sourceZone, g.sourceCardId)) {
            continue;
        }
        kept.append(g);
    }
    grants = kept;
}

ServerInfo_PlayState stateOf(Server_Game *game, const rules::CardScriptLibrary &library, int playerId)
{
    ServerInfo_PlayState state;
    const auto history = game->getTurnHistory();
    state.set_lands_played(history ? history->landPlays.value(playerId, 0) : 0);
    state.set_max_land_plays(maxLandPlays(game, playerId));
    QSet<QString> listed; // a card in two limited groups is still listed once
    for (const PlayPermission &p : playPermissionsOf(game, library, playerId)) {
        const QString key = QStringLiteral("%1/%2/%3/%4/%5")
                                .arg(p.cardPlayerId)
                                .arg(p.zone)
                                .arg(p.cardId)
                                .arg(p.sourcePlayerId)
                                .arg(p.sourceCardId);
        if (listed.contains(key)) {
            continue;
        }
        listed.insert(key);
        auto *out = state.add_permissions();
        out->set_card_player_id(p.cardPlayerId);
        out->set_zone(p.zone.toStdString());
        out->set_card_id(p.cardId);
        out->set_source_player_id(p.sourcePlayerId);
        out->set_source_card_id(p.sourceCardId);
        out->set_duration(static_cast<ServerInfo_PlayPermission::Duration>(p.duration));
    }
    return state;
}
} // namespace

void PlayPermissionBook::remove(const PlayPermission &grant)
{
    for (int i = grants.size() - 1; i >= 0; --i) {
        const PlayPermission &g = grants[i];
        if (g.playerId == grant.playerId && g.cardPlayerId == grant.cardPlayerId && g.zone == grant.zone &&
            g.cardId == grant.cardId && g.sourcePlayerId == grant.sourcePlayerId &&
            g.sourceCardId == grant.sourceCardId) {
            grants.removeAt(i);
        }
    }
}

void PlayPermissionBook::add(const PlayPermission &grant)
{
    for (PlayPermission &existing : grants) {
        if (existing.playerId == grant.playerId && existing.cardPlayerId == grant.cardPlayerId &&
            existing.zone == grant.zone && existing.cardId == grant.cardId &&
            existing.sourcePlayerId == grant.sourcePlayerId && existing.sourceCardId == grant.sourceCardId &&
            (existing.limitGroup > 0) == (grant.limitGroup > 0) &&
            (grant.limitGroup == 0 || existing.limitGroup == grant.limitGroup)) {
            existing = grant;
            return;
        }
    }
    grants.append(grant);
}

int maxLandPlays(Server_Game *game, int playerId)
{
    const rules::CardScriptLibrary *library = libraryOf(game);
    if (!library || !game->getAutomateCardEffects()) {
        return 1;
    }
    int extra = 0;
    for (Server_Player *controller : livePlayers(game)) {
        const Server_CardZone *table = controller->getZones().value(ZoneNames::TABLE, nullptr);
        if (!table) {
            continue;
        }
        const bool isController = controller->getPlayerId() == playerId;
        for (const Server_Card *card : table->getCards()) {
            if (card->getFaceDown() || card->isOfferedTrigger()) {
                continue;
            }
            const rules::CardFace *face = faceOf(*library, card);
            if (!face) {
                continue;
            }
            for (const rules::ScriptAbility &ability : liveStaticsOf(card, *face)) {
                const rules::LandPlayStatic spec = rules::LandPlayStatic::parse(ability);
                if (!spec.isSupported() || !spec.affects(isController)) {
                    continue;
                }
                if (spec.unlimited) {
                    return kUnlimitedLandPlays;
                }
                extra += spec.extra;
            }
        }
    }
    // The statics of an Effect lasting this turn ("you may play an additional land this turn").
    for (const serverrules::EffectStaticSource &effect : serverrules::effectStaticSources(game, *library)) {
        const rules::LandPlayStatic spec = rules::LandPlayStatic::parse(effect.ability);
        if (!spec.isSupported() || !effect.controller || !spec.affects(effect.controller->getPlayerId() == playerId)) {
            continue;
        }
        if (spec.unlimited) {
            return kUnlimitedLandPlays;
        }
        extra += spec.extra;
    }
    return 1 + extra;
}

QList<PlayPermission> playPermissionsOf(Server_Game *game, const rules::CardScriptLibrary &library, int playerId)
{
    QList<PlayPermission> result;
    if (!game->getAutomateCardEffects()) {
        return result;
    }
    PlayPermissionBook &book = game->getPlayBook();
    pruneGrants(game, book.grants, book.lastEpoch);
    addStaticPermissions(game, library, livePlayers(game), playerId, result);
    for (const PlayPermission &g : book.grants) {
        if (g.playerId == playerId) {
            result.append(g);
        }
    }
    if (result.size() > kMaxPermissionsPerPlayer) {
        result = result.mid(0, kMaxPermissionsPerPlayer);
    }
    return result;
}

void fillPlayState(Server_Game *game, int playerId, ServerInfo_PlayerProperties &props)
{
    const rules::CardScriptLibrary *library = libraryOf(game);
    if (!library || !game->getAutomateCardEffects() || !game->getGameStarted()) {
        return;
    }
    props.mutable_play_state()->CopyFrom(stateOf(game, *library, playerId));
}

PlayCheck beginManualPlay(Server_Game *game, int playerId, const GameCommand &command)
{
    PlayCheck check;
    const rules::CardScriptLibrary *library = libraryOf(game);
    if (!library || !game->getAutomateCardEffects() || !command.HasExtension(Command_MoveCard::ext)) {
        return check;
    }
    const Command_MoveCard &move = command.GetExtension(Command_MoveCard::ext);
    const int startId = move.has_start_player_id() ? move.start_player_id() : playerId;
    if (move.target_zone() != ZoneNames::TABLE || move.target_player_id() != playerId || startId != playerId ||
        move.start_zone() == ZoneNames::TABLE) {
        return check;
    }
    check.relevant = true;
    if (move.start_zone() != ZoneNames::HAND) {
        for (const PlayPermission &p : playPermissionsOf(game, *library, playerId)) {
            if (p.cardPlayerId == playerId && p.zone == QString::fromStdString(move.start_zone())) {
                check.permittedCardIds.insert(p.cardId);
            }
        }
    }
    check.startZone = QString::fromStdString(move.start_zone());
    return check;
}

void finishManualPlay(Server_Game *game, int playerId, const PlayCheck &check, GameEventStorage &ges)
{
    const rules::CardScriptLibrary *library = libraryOf(game);
    if (!check.relevant || !library) {
        return;
    }
    for (const QPointer<QObject> &entered : game->enteredCards()) {
        const auto *card = qobject_cast<const Server_Card *>(entered.data());
        if (!card || card->getFaceDown() || card->getDestroyOnZoneChange() || !card->getZone() ||
            card->getZone()->getPlayer()->getPlayerId() != playerId || card->getZone()->getName() != ZoneNames::TABLE) {
            continue;
        }
        if (check.startZone != ZoneNames::HAND && !check.permittedCardIds.contains(card->getId())) {
            continue; // a land put onto the battlefield by hand from a zone it may not be played from is not a play
        }
        const rules::CardFacts facts = factsOf(*library, card, true);
        if (!facts.typesKnown || !facts.types.contains(QStringLiteral("Land"))) {
            continue;
        }
        const int played = game->noteLandPlayed(playerId);
        if (game->getAutomateCardEffects()) {
            game->noteCardEvent(rules::TriggerSpec::Event::LandPlayed, const_cast<Server_Card *>(card), -1, nullptr,
                                check.startZone);
        }
        const int most = maxLandPlays(game, playerId);
        if (most != kUnlimitedLandPlays && played > most) {
            Event_GameLogNotice notice;
            notice.set_notice_type(Event_GameLogNotice::LAND_PLAY_LIMIT);
            notice.set_value(played);
            notice.set_card_id(card->getId());
            notice.set_card_name(card->getName().toStdString());
            ges.enqueueGameEvent(notice, playerId);
        }
    }
}

void flushPlayState(Server_Game *game, GameEventStorage &ges)
{
    const rules::CardScriptLibrary *library = libraryOf(game);
    if (!library || !game->getAutomateCardEffects() || !game->getGameStarted()) {
        return;
    }
    PlayPermissionBook &book = game->getPlayBook();
    static const QByteArray baseline = [] {
        ServerInfo_PlayState state;
        state.set_lands_played(0);
        state.set_max_land_plays(1);
        return QByteArray::fromStdString(state.SerializeAsString());
    }();
    for (Server_Player *player : livePlayers(game)) {
        const ServerInfo_PlayState state = stateOf(game, *library, player->getPlayerId());
        const QByteArray bytes = QByteArray::fromStdString(state.SerializeAsString());
        if (bytes == book.sent.value(player->getPlayerId(), baseline)) {
            continue;
        }
        book.sent.insert(player->getPlayerId(), bytes);
        Event_PlayerPropertiesChanged event;
        event.mutable_player_properties()->mutable_play_state()->CopyFrom(state);
        ges.enqueueGameEvent(event, player->getPlayerId());
    }
}

} // namespace serverrules
