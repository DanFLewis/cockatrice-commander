#include "server_card_effects.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"
#include "server_response_containers.h"

#include <QMap>
#include <QPair>
#include <QSet>
#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/command_attach_card.pb.h>
#include <libcockatrice/protocol/pb/command_create_token.pb.h>
#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/command_set_card_counter.pb.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/rules/valid_selector.h>
#include <libcockatrice/utility/zone_names.h>

namespace
{

struct Step
{
    enum Kind
    {
        Draw,
        Life,
        Destroy,
    } kind;
    QList<Server_Player *> players;
    int amount = 0;
    QMap<Server_Player *, QList<int>> cards; ///< Destroy: card ids per battlefield owner
};

QList<Server_Player *> livePlayers(Server_Game *game)
{
    QList<Server_Player *> players;
    for (Server_AbstractPlayer *p : game->getPlayers()) {
        auto *player = dynamic_cast<Server_Player *>(p);
        if (player && !player->getConceded()) {
            players.append(player);
        }
    }
    return players;
}

Server_Player *findLivePlayer(Server_Game *game, int playerId)
{
    auto *player = qobject_cast<Server_Player *>(game->getPlayers().value(playerId, nullptr));
    return (player && !player->getConceded()) ? player : nullptr;
}

/// The card's script face, or nullptr for cards without one (most tokens).
const rules::CardFace *faceOf(const rules::CardScriptLibrary &library, const Server_Card *card)
{
    const auto lookup = library.find(card->getName());
    if (!lookup) {
        return nullptr;
    }
    return &lookup.script->faces[qMax(0, lookup.face)];
}

rules::CardFacts factsOf(const rules::CardScriptLibrary &library, const Server_Card *card, bool youControl)
{
    rules::CardFacts facts;
    facts.tapped = card->getTapped();
    facts.youControl = youControl;
    if (card->getFaceDown()) {
        facts.typesKnown = true; // a face-down permanent is a 2/2 creature with no other types
        facts.types = {QStringLiteral("Creature")};
    } else if (const rules::CardFace *face = faceOf(library, card)) {
        facts.typesKnown = true;
        facts.types = face->types.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    } else if (!card->getPT().isEmpty()) {
        facts.types = {QStringLiteral("Creature")}; // a token with P/T; its other types are unknown
    }
    return facts;
}

bool isIndestructible(const rules::CardScriptLibrary &library, const Server_Card *card)
{
    const rules::CardFace *face = card->getFaceDown() ? nullptr : faceOf(library, card);
    return face && face->keywords.contains(QStringLiteral("Indestructible"));
}

ResolveSnapshotCard snapshotCard(const Server_Card *card, int ownerId)
{
    ResolveSnapshotCard snap;
    snap.playerId = ownerId;
    snap.cardId = card->getId();
    snap.wasToken = card->getDestroyOnZoneChange();
    snap.name = card->getName();
    snap.providerId = card->getProviderId();
    snap.x = card->getX();
    snap.y = card->getY();
    snap.faceDown = card->getFaceDown();
    snap.tapped = card->getTapped();
    snap.attacking = card->getAttacking();
    snap.doesntUntap = card->getDoesntUntap();
    snap.color = card->getColor();
    snap.pt = card->getPT();
    snap.annotation = card->getAnnotation();
    snap.counters = card->getCounters();
    if (Server_Card *parent = card->getParentCard()) {
        if (parent->getZone() && parent->getZone()->getPlayer()) {
            snap.attachPlayerId = parent->getZone()->getPlayer()->getPlayerId();
            snap.attachZone = parent->getZone()->getName();
            snap.attachCardId = parent->getId();
        }
    }
    return snap;
}

void restoreCardState(Server_Player *owner,
                      const QString &zoneName,
                      Server_Card *card,
                      const ResolveSnapshotCard &snap,
                      GameEventStorage &ges)
{
    if (!card) {
        return;
    }
    const int ownerId = owner->getPlayerId();
    const int cardId = card->getId();
    if (snap.tapped && !card->getTapped()) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrTapped, QStringLiteral("1"));
    }
    if (snap.attacking && !card->getAttacking()) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrAttacking, QStringLiteral("1"));
    }
    if (snap.doesntUntap && !card->getDoesntUntap()) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrDoesntUntap, QStringLiteral("1"));
    }
    if (!snap.annotation.isEmpty() && card->getAnnotation() != snap.annotation) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrAnnotation, snap.annotation);
    }
    if (!snap.pt.isEmpty() && card->getPT() != snap.pt) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrPT, snap.pt);
    }
    if (!snap.color.isEmpty() && card->getColor() != snap.color) {
        owner->setCardAttrHelper(ges, ownerId, zoneName, cardId, AttrColor, snap.color);
    }
    ResponseContainer rc(0);
    for (auto it = snap.counters.cbegin(); it != snap.counters.cend(); ++it) {
        if (it.value() == 0) {
            continue;
        }
        Command_SetCardCounter cmd;
        cmd.set_zone(zoneName.toStdString());
        cmd.set_card_id(cardId);
        cmd.set_counter_id(it.key());
        cmd.set_counter_value(it.value());
        owner->cmdSetCardCounter(cmd, rc, ges);
    }
}

Server_Card *recreateToken(Server_Player *owner,
                           const QString &zoneName,
                           const ResolveSnapshotCard &snap,
                           GameEventStorage &ges)
{
    Server_CardZone *zone = owner->getZones().value(zoneName);
    if (!zone) {
        return nullptr;
    }
    QSet<int> beforeIds;
    for (const Server_Card *c : zone->getCards()) {
        beforeIds.insert(c->getId());
    }
    Command_CreateToken cmd;
    cmd.set_zone(zoneName.toStdString());
    cmd.set_card_name(snap.name.toStdString());
    cmd.set_card_provider_id(snap.providerId.toStdString());
    cmd.set_color(snap.color.toStdString());
    cmd.set_pt(snap.pt.toStdString());
    cmd.set_annotation(snap.annotation.toStdString());
    cmd.set_destroy_on_zone_change(true);
    cmd.set_face_down(snap.faceDown);
    cmd.set_x(snap.x);
    cmd.set_y(snap.y);
    ResponseContainer rc(0);
    if (owner->cmdCreateToken(cmd, rc, ges) != Response::RespOk) {
        return nullptr;
    }
    for (Server_Card *c : zone->getCards()) {
        if (!beforeIds.contains(c->getId())) {
            return c;
        }
    }
    return nullptr;
}

} // namespace

CardEffectResolver::CardEffectResolver(Server_Game *_game,
                                       Server_Player *_caster,
                                       const rules::CardScriptLibrary &_library)
    : game(_game), caster(_caster), library(_library)
{
}

QString CardEffectResolver::resolve(Server_Card *card,
                                    Server_CardZone *stack,
                                    GameEventStorage &ges,
                                    ResolveRecord *recordOut)
{
    if (card->getFaceDown()) {
        return QStringLiteral("face-down spells are resolved by hand");
    }
    const auto lookup = library.find(card->getName());
    if (!lookup) {
        return QStringLiteral("no card script for this card");
    }
    if (lookup.face < 0) {
        return QStringLiteral("split card: resolve the half you cast by hand");
    }
    const rules::CardFace &face = lookup.script->faces[lookup.face];
    const rules::FaceSupport support = rules::checkSupport(face);
    if (support.vetoed) {
        return QStringLiteral("this card has effects the server does not automate (%1)")
            .arg(support.vetoReasons.join(QStringLiteral(", ")));
    }

    int spell = -1;
    for (int i = 0; i < face.abilities.size(); ++i) {
        if (face.abilities[i].kind == QLatin1String("SP")) {
            if (spell != -1) {
                return QStringLiteral("this spell has several modes; resolve it by hand");
            }
            spell = i;
        }
    }
    if (spell == -1) {
        return QStringLiteral("not a spell with an effect to resolve");
    }
    const QString source = QStringLiteral("A:%1").arg(spell);
    for (const rules::AbilitySupport &a : support.abilities) {
        if (a.source == source && !a.supported) {
            return QStringLiteral("not automated yet (%1)").arg(a.reasons.join(QStringLiteral(", ")));
        }
    }

    // Plan every step before changing anything.
    const QList<Server_Player *> players = livePlayers(game);
    auto definedPlayers = [&](const QString &defined) {
        QList<Server_Player *> result;
        for (Server_Player *p : players) {
            const bool you = p == caster;
            if (defined == QLatin1String("Player") || (defined == QLatin1String("You") && you) ||
                (defined != QLatin1String("You") && defined != QLatin1String("Player") && !you)) {
                result.append(p);
            }
        }
        return result;
    };

    QList<Step> steps;
    rules::ScriptAbility link = face.abilities[spell];
    for (int depth = 0; link.isValid() && depth <= 16; ++depth) {
        if (link.has(QStringLiteral("ValidTgts"))) {
            return QStringLiteral("spells with targets are not automated yet");
        }
        const QString api = link.api;
        const QString defined = link.param(QStringLiteral("Defined"), QStringLiteral("You")).trimmed();
        if (api == QLatin1String("Draw")) {
            steps.append({Step::Draw, definedPlayers(defined), link.param(QStringLiteral("NumCards"), "1").toInt()});
        } else if (api == QLatin1String("GainLife") || api == QLatin1String("LoseLife")) {
            const int amount = link.param(QStringLiteral("LifeAmount"), "1").toInt();
            for (const Server_Player *p : definedPlayers(defined)) {
                if (!p->hasLifeCounter()) {
                    return QStringLiteral("%1 has no life counter").arg(QString::fromStdString(p->getUserInfo()->name()));
                }
            }
            steps.append({Step::Life, definedPlayers(defined), api == QLatin1String("GainLife") ? amount : -amount});
        } else if (api == QLatin1String("DestroyAll")) {
            const QString valid = link.param(QStringLiteral("ValidCards"));
            const rules::ValidSelector selector = rules::ValidSelector::parse(valid);
            Step step{Step::Destroy, {}, 0};
            for (Server_Player *p : players) {
                Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
                for (const Server_Card *permanent : table ? table->getCards() : QList<Server_Card *>()) {
                    const rules::Match m = selector.matches(factsOf(library, permanent, p == caster));
                    if (m == rules::Match::Unknown) {
                        return QStringLiteral("can't tell whether %1 is %2; resolve it by hand")
                            .arg(permanent->getName(), valid);
                    }
                    if (m == rules::Match::Yes && !isIndestructible(library, permanent)) {
                        step.cards[p].append(permanent->getId());
                    }
                }
            }
            steps.append(step);
        } else if (api != QLatin1String("Cleanup")) {
            return QStringLiteral("%1 is not resolved by the server yet").arg(api);
        }
        const QString sub = link.param(QStringLiteral("SubAbility"));
        if (sub.isEmpty()) {
            break;
        }
        link = rules::ScriptAbility::parse(face.svars.value(sub));
    }

    ResolveRecord record;
    record.casterPlayerId = caster->getPlayerId();
    record.spellCardId = card->getId();
    record.spellName = card->getFaceDown() ? QString() : card->getName();
    record.spellWasToken = card->getDestroyOnZoneChange();
    record.originalStackIndex = qMax(0, stack->getCards().indexOf(card));
    record.spellSnapshot = snapshotCard(card, caster->getPlayerId());

    for (const Step &step : steps) {
        switch (step.kind) {
            case Step::Draw:
                for (Server_Player *p : step.players) {
                    Server_CardZone *hand = p->getZones().value(ZoneNames::HAND);
                    QSet<int> beforeIds;
                    if (hand) {
                        for (const Server_Card *c : hand->getCards()) {
                            beforeIds.insert(c->getId());
                        }
                    }
                    p->drawCards(ges, step.amount);
                    ResolveUndoStep undoStep;
                    undoStep.kind = ResolveUndoStep::Draw;
                    undoStep.playerId = p->getPlayerId();
                    if (hand) {
                        for (const Server_Card *c : hand->getCards()) {
                            if (!beforeIds.contains(c->getId())) {
                                undoStep.drawnCardIds.append(c->getId());
                            }
                        }
                    }
                    if (!undoStep.drawnCardIds.isEmpty()) {
                        record.steps.append(undoStep);
                    }
                }
                break;
            case Step::Life:
                for (Server_Player *p : step.players) {
                    const int before = p->getLifeTotal();
                    p->changeLife(step.amount, ges);
                    const int delta = p->getLifeTotal() - before;
                    if (delta != 0) {
                        ResolveUndoStep undoStep;
                        undoStep.kind = ResolveUndoStep::Life;
                        undoStep.playerId = p->getPlayerId();
                        undoStep.lifeDelta = delta;
                        record.steps.append(undoStep);
                    }
                }
                break;
            case Step::Destroy: {
                QSet<QPair<int, int>> destroyingSet;
                for (auto it = step.cards.cbegin(); it != step.cards.cend(); ++it) {
                    for (int id : it.value()) {
                        destroyingSet.insert({it.key()->getPlayerId(), id});
                    }
                }
                ResolveUndoStep undoStep;
                undoStep.kind = ResolveUndoStep::Destroy;
                for (auto it = step.cards.cbegin(); it != step.cards.cend(); ++it) {
                    Server_Player *owner = it.key();
                    Server_CardZone *table = owner->getZones().value(ZoneNames::TABLE);
                    for (int id : it.value()) {
                        Server_Card *permanent = table ? table->getCard(id) : nullptr;
                        if (!permanent) {
                            continue;
                        }
                        undoStep.destroyed.append(snapshotCard(permanent, owner->getPlayerId()));
                        for (Server_Card *attached : permanent->getAttachedCards()) {
                            if (attached->getZone() && attached->getZone()->getPlayer()) {
                                const int attOwner = attached->getZone()->getPlayer()->getPlayerId();
                                if (!destroyingSet.contains({attOwner, attached->getId()})) {
                                    undoStep.detachedAttachments.append(
                                        {attOwner, attached->getId(), owner->getPlayerId(), permanent->getId()});
                                }
                            }
                        }
                    }
                }
                for (auto it = step.cards.cbegin(); it != step.cards.cend(); ++it) {
                    QList<CardToMove *> moves;
                    for (int id : it.value()) {
                        auto *move = new CardToMove;
                        move->set_card_id(id);
                        moves.append(move);
                    }
                    it.key()->moveCard(ges, it.key()->getZones().value(ZoneNames::TABLE),
                                       QList<const CardToMove *>(moves.cbegin(), moves.cend()),
                                       it.key()->getZones().value(ZoneNames::GRAVE), 0, 0);
                    qDeleteAll(moves);
                }
                if (!undoStep.destroyed.isEmpty()) {
                    record.steps.append(undoStep);
                }
                break;
            }
        }
    }

    CardToMove spellMove;
    spellMove.set_card_id(card->getId());
    caster->moveCard(ges, stack, {&spellMove}, caster->getZones().value(ZoneNames::GRAVE), 0, 0);

    if (recordOut) {
        *recordOut = std::move(record);
    }
    return {};
}

QString CardEffectResolver::undo(Server_Game *game, const ResolveRecord &record, GameEventStorage &ges)
{
    // Phase 1: check every precondition before mutating anything.
    Server_Player *caster = findLivePlayer(game, record.casterPlayerId);
    if (!caster) {
        return QStringLiteral("the caster is no longer in the game");
    }
    Server_CardZone *casterStack = caster->getZones().value(ZoneNames::STACK);
    Server_CardZone *casterGrave = caster->getZones().value(ZoneNames::GRAVE);
    if (!casterStack || !casterGrave) {
        return QStringLiteral("caster zones are unavailable");
    }
    if (!record.spellWasToken && !casterGrave->getCard(record.spellCardId)) {
        return QStringLiteral("%1 is no longer in the graveyard")
            .arg(record.spellName.isEmpty() ? QStringLiteral("the resolved spell") : record.spellName);
    }

    for (const ResolveUndoStep &step : record.steps) {
        switch (step.kind) {
            case ResolveUndoStep::Draw: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                if (!p) {
                    return QStringLiteral("an affected player is no longer in the game");
                }
                Server_CardZone *hand = p->getZones().value(ZoneNames::HAND);
                Server_CardZone *deck = p->getZones().value(ZoneNames::DECK);
                if (!hand || !deck) {
                    return QStringLiteral("%1's zones are unavailable").arg(p->getPlayerName());
                }
                for (int cardId : step.drawnCardIds) {
                    if (!hand->getCard(cardId)) {
                        return QStringLiteral("a card drawn by %1 is no longer in hand").arg(p->getPlayerName());
                    }
                }
                break;
            }
            case ResolveUndoStep::Life: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                if (!p) {
                    return QStringLiteral("an affected player is no longer in the game");
                }
                if (!p->hasLifeCounter()) {
                    return QStringLiteral("%1 has no life counter").arg(p->getPlayerName());
                }
                break;
            }
            case ResolveUndoStep::Destroy: {
                for (const ResolveSnapshotCard &snap : step.destroyed) {
                    Server_Player *owner = findLivePlayer(game, snap.playerId);
                    if (!owner) {
                        return QStringLiteral("an affected player is no longer in the game");
                    }
                    Server_CardZone *grave = owner->getZones().value(ZoneNames::GRAVE);
                    Server_CardZone *table = owner->getZones().value(ZoneNames::TABLE);
                    if (!grave || !table) {
                        return QStringLiteral("%1's zones are unavailable").arg(owner->getPlayerName());
                    }
                    if (!snap.wasToken && !grave->getCard(snap.cardId)) {
                        return QStringLiteral("%1 is no longer in %2's graveyard")
                            .arg(snap.name, owner->getPlayerName());
                    }
                }
                break;
            }
        }
    }

    // Phase 2: apply exact inverse operations in reverse order.
    if (record.spellWasToken) {
        Server_Card *restoredSpell = recreateToken(caster, ZoneNames::STACK, record.spellSnapshot, ges);
        restoreCardState(caster, ZoneNames::STACK, restoredSpell, record.spellSnapshot, ges);
    } else {
        CardToMove spellReturn;
        spellReturn.set_card_id(record.spellCardId);
        spellReturn.set_face_down(record.spellSnapshot.faceDown);
        const int stackPos = qMin(record.originalStackIndex, casterStack->getCards().size());
        caster->moveCard(ges, casterGrave, {&spellReturn}, casterStack, stackPos, 0, false);
        restoreCardState(caster, ZoneNames::STACK, casterStack->getCard(record.spellCardId), record.spellSnapshot, ges);
    }

    for (int i = record.steps.size() - 1; i >= 0; --i) {
        const ResolveUndoStep &step = record.steps.at(i);
        switch (step.kind) {
            case ResolveUndoStep::Destroy: {
                // Map original (playerId, cardId) -> restored card id (tokens receive a fresh id).
                QMap<QPair<int, int>, int> restoredIds;
                for (const ResolveSnapshotCard &snap : step.destroyed) {
                    Server_Player *owner = findLivePlayer(game, snap.playerId);
                    Server_CardZone *grave = owner->getZones().value(ZoneNames::GRAVE);
                    Server_CardZone *table = owner->getZones().value(ZoneNames::TABLE);
                    Server_Card *restored = nullptr;
                    if (snap.wasToken) {
                        restored = recreateToken(owner, ZoneNames::TABLE, snap, ges);
                    } else {
                        CardToMove ret;
                        ret.set_card_id(snap.cardId);
                        ret.set_face_down(snap.faceDown);
                        ret.set_tapped(snap.tapped);
                        if (!snap.pt.isEmpty()) {
                            ret.set_pt(snap.pt.toStdString());
                        }
                        owner->moveCard(ges, grave, {&ret}, table, snap.x, snap.y, false);
                        restored = table->getCard(snap.cardId);
                    }
                    if (restored) {
                        restoreCardState(owner, ZoneNames::TABLE, restored, snap, ges);
                        restoredIds.insert({snap.playerId, snap.cardId}, restored->getId());
                    }
                }

                // Re-attach cards that were attached to destroyed permanents (both destroyed auras
                // and surviving equipment/auras).
                ResponseContainer rc(0);
                for (const ResolveSnapshotCard &snap : step.destroyed) {
                    if (snap.attachPlayerId < 0 || snap.attachCardId < 0 || snap.attachZone != ZoneNames::TABLE) {
                        continue;
                    }
                    const int newChildId = restoredIds.value({snap.playerId, snap.cardId}, -1);
                    const int newParentId =
                        restoredIds.value({snap.attachPlayerId, snap.attachCardId}, snap.attachCardId);
                    Server_Player *childOwner = findLivePlayer(game, snap.playerId);
                    Server_Player *parentOwner = findLivePlayer(game, snap.attachPlayerId);
                    if (!childOwner || !parentOwner || newChildId < 0) {
                        continue;
                    }
                    Server_CardZone *parentTable = parentOwner->getZones().value(ZoneNames::TABLE);
                    if (parentTable && parentTable->getCard(newParentId)) {
                        Command_AttachCard cmd;
                        cmd.set_start_zone(ZoneNames::TABLE);
                        cmd.set_card_id(newChildId);
                        cmd.set_target_player_id(snap.attachPlayerId);
                        cmd.set_target_zone(ZoneNames::TABLE);
                        cmd.set_target_card_id(newParentId);
                        childOwner->cmdAttachCard(cmd, rc, ges);
                    }
                }
                for (const ResolveDetachedAttachment &att : step.detachedAttachments) {
                    Server_Player *attOwner = findLivePlayer(game, att.attachedPlayerId);
                    Server_Player *parentOwner = findLivePlayer(game, att.parentPlayerId);
                    const int newParentId = restoredIds.value({att.parentPlayerId, att.parentCardId}, -1);
                    if (!attOwner || !parentOwner || newParentId < 0) {
                        continue;
                    }
                    Server_CardZone *attTable = attOwner->getZones().value(ZoneNames::TABLE);
                    Server_CardZone *parentTable = parentOwner->getZones().value(ZoneNames::TABLE);
                    if (attTable && attTable->getCard(att.attachedCardId) && parentTable &&
                        parentTable->getCard(newParentId)) {
                        Command_AttachCard cmd;
                        cmd.set_start_zone(ZoneNames::TABLE);
                        cmd.set_card_id(att.attachedCardId);
                        cmd.set_target_player_id(att.parentPlayerId);
                        cmd.set_target_zone(ZoneNames::TABLE);
                        cmd.set_target_card_id(newParentId);
                        attOwner->cmdAttachCard(cmd, rc, ges);
                    }
                }
                break;
            }
            case ResolveUndoStep::Life: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                p->changeLife(-step.lifeDelta, ges);
                break;
            }
            case ResolveUndoStep::Draw: {
                Server_Player *p = findLivePlayer(game, step.playerId);
                Server_CardZone *hand = p->getZones().value(ZoneNames::HAND);
                Server_CardZone *deck = p->getZones().value(ZoneNames::DECK);
                // Put cards back on top of library in reverse draw order so the library's top
                // order matches what it was before the resolve.
                for (int k = step.drawnCardIds.size() - 1; k >= 0; --k) {
                    const int cardId = step.drawnCardIds.at(k);
                    CardToMove ret;
                    ret.set_card_id(cardId);
                    p->moveCard(ges, hand, {&ret}, deck, 0, 0, false, false);
                    p->forgetDrawnCard(cardId);
                }
                break;
            }
        }
    }

    return {};
}
