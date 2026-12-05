#include "server_combat.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"
#include "server_response_containers.h"

#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/command_confirm_combat.pb.h>
#include <libcockatrice/protocol/pb/command_declare_attacker.pb.h>
#include <libcockatrice/protocol/pb/event_combat_changed.pb.h>
#include <libcockatrice/protocol/pb/serverinfo_combat.pb.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/utility/zone_names.h>

const CombatAttack *CombatState::findAttack(int attackerPlayerId, int attackerCardId) const
{
    for (const CombatAttack &attack : attacks) {
        if (attack.attackerPlayerId == attackerPlayerId && attack.attackerCardId == attackerCardId) {
            return &attack;
        }
    }
    return nullptr;
}

void CombatState::setAttack(const CombatAttack &attack)
{
    for (CombatAttack &existing : attacks) {
        if (existing.attackerPlayerId == attack.attackerPlayerId && existing.attackerCardId == attack.attackerCardId) {
            existing.defenderPlayerId = attack.defenderPlayerId;
            existing.defenderCardId = attack.defenderCardId;
            return;
        }
    }
    attacks.append(attack);
}

bool CombatState::removeAttack(int attackerPlayerId, int attackerCardId)
{
    for (int i = 0; i < attacks.size(); ++i) {
        if (attacks[i].attackerPlayerId == attackerPlayerId && attacks[i].attackerCardId == attackerCardId) {
            attacks.removeAt(i);
            tappedByDeclare_.remove({attackerPlayerId, attackerCardId});
            return true;
        }
    }
    return false;
}

bool CombatState::removeCard(int playerId, int cardId)
{
    bool changed = removeAttack(playerId, cardId);
    // An attack on a permanent that is gone is dropped: the creature is left attacking by hand.
    for (int i = attacks.size() - 1; i >= 0; --i) {
        CombatAttack &attack = attacks[i];
        if (attack.defenderPlayerId == playerId && attack.defenderCardId == cardId) {
            attacks.removeAt(i);
            changed = true;
        } else if (attack.blockers.removeAll({playerId, cardId}) > 0) {
            changed = true;
        }
    }
    if (tappedByDeclare_.remove({playerId, cardId})) {
        changed = true;
    }
    return changed;
}

bool CombatState::removePlayer(int playerId)
{
    bool changed = false;
    for (int i = attacks.size() - 1; i >= 0; --i) {
        CombatAttack &attack = attacks[i];
        if (attack.attackerPlayerId == playerId || attack.defenderPlayerId == playerId) {
            attacks.removeAt(i);
            changed = true;
            continue;
        }
        for (int j = attack.blockers.size() - 1; j >= 0; --j) {
            if (attack.blockers[j].first == playerId) {
                attack.blockers.removeAt(j);
                changed = true;
            }
        }
    }
    for (const auto &entry : QSet<QPair<int, int>>(tappedByDeclare_)) {
        if (entry.first == playerId) {
            tappedByDeclare_.remove(entry);
        }
    }
    return changed;
}

bool CombatState::clear()
{
    const bool changed = isActive() || damageStep_ != 0;
    attacks.clear();
    attackersConfirmed_ = false;
    blockersConfirmed_ = false;
    damageStep_ = 0;
    tappedByDeclare_.clear();
    return changed;
}

void CombatState::fillInfo(ServerInfo_Combat *info) const
{
    for (const CombatAttack &attack : attacks) {
        ServerInfo_Combat::Attack *out = info->add_attack();
        out->set_attacker_player_id(attack.attackerPlayerId);
        out->set_attacker_card_id(attack.attackerCardId);
        out->set_defender_player_id(attack.defenderPlayerId);
        out->set_defender_card_id(attack.defenderCardId);
        for (const auto &blocker : attack.blockers) {
            ServerInfo_Combat::Blocker *b = out->add_blocker();
            b->set_player_id(blocker.first);
            b->set_card_id(blocker.second);
        }
    }
    info->set_attackers_confirmed(attackersConfirmed_);
    info->set_blockers_confirmed(blockersConfirmed_);
    info->set_damage_step(damageStep_);
}

namespace
{

/// The card's script face, or nullptr for cards without one (most tokens).
const rules::CardFace *faceOf(const rules::CardScriptLibrary &library, const Server_Card *card)
{
    const auto lookup = library.find(card->getName());
    if (!lookup) {
        return nullptr;
    }
    return &lookup.script->faces[qMax(0, lookup.face)];
}

/// Fills @p types with the card's type words and returns true, or returns false when they are unknown
/// (a token without a script and without P/T).
bool typesOf(const rules::CardScriptLibrary &library, const Server_Card *card, QStringList &types)
{
    if (card->getFaceDown()) {
        types = {QStringLiteral("Creature")};
        return true;
    }
    if (const rules::CardFace *face = faceOf(library, card)) {
        types = face->types.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        return true;
    }
    if (!card->getPT().isEmpty()) {
        types = {QStringLiteral("Creature")}; // a token with P/T; its other types are unknown
        return true;
    }
    return false;
}

/// Keywords (K: lines) of the card's own face. Granted keywords and script-less tokens are unseen.
bool hasKeyword(const rules::CardScriptLibrary &library, const Server_Card *card, const QString &keyword)
{
    const rules::CardFace *face = card->getFaceDown() ? nullptr : faceOf(library, card);
    return face && face->keywords.contains(keyword);
}

QString nameOf(const Server_Card *card)
{
    return card->getFaceDown() ? QStringLiteral("a face-down card") : card->getName();
}

Server_Player *findLivePlayer(Server_Game *game, int playerId)
{
    auto *player = qobject_cast<Server_Player *>(game->getPlayers().value(playerId, nullptr));
    return (player && !player->getConceded()) ? player : nullptr;
}

void setAttr(GameEventStorage &ges, Server_Player *player, int cardId, CardAttribute attribute, const char *value)
{
    player->setCardAttrHelper(ges, player->getPlayerId(), ZoneNames::TABLE, cardId, attribute, value);
}

} // namespace

namespace combat
{

void sendChanged(Server_Game *game, GameEventStorage &ges)
{
    Event_CombatChanged event;
    game->getCombat().fillInfo(event.mutable_combat());
    ges.enqueueGameEvent(event, -1);
}

/// Turns the attacking flag off on attackers whose attack was dropped from @p before, except those of
/// @p exceptPlayerId (who is leaving or whose card is leaving) and @p exceptCardId.
static void clearDroppedAttackers(Server_Game *game,
                                  GameEventStorage &ges,
                                  const QList<CombatAttack> &before,
                                  int exceptPlayerId,
                                  int exceptCardId)
{
    for (const CombatAttack &attack : before) {
        if (game->getCombat().findAttack(attack.attackerPlayerId, attack.attackerCardId) ||
            (attack.attackerPlayerId == exceptPlayerId &&
             (exceptCardId == -1 || attack.attackerCardId == exceptCardId))) {
            continue;
        }
        Server_Player *player = findLivePlayer(game, attack.attackerPlayerId);
        Server_CardZone *table = player ? player->getZones().value(ZoneNames::TABLE) : nullptr;
        const Server_Card *card = table ? table->getCard(attack.attackerCardId) : nullptr;
        if (card && card->getAttacking()) {
            setAttr(ges, player, attack.attackerCardId, AttrAttacking, "0");
        }
    }
}

void cardLeft(Server_Game *game, GameEventStorage &ges, int playerId, int cardId, bool asAttackerOnly)
{
    CombatState &state = game->getCombat();
    const QList<CombatAttack> before = state.getAttacks();
    const bool changed = asAttackerOnly ? state.removeAttack(playerId, cardId) : state.removeCard(playerId, cardId);
    if (changed) {
        if (!asAttackerOnly) {
            clearDroppedAttackers(game, ges, before, playerId, cardId);
        }
        sendChanged(game, ges);
    }
}

void playerLeft(Server_Game *game, GameEventStorage &ges, int playerId)
{
    const QList<CombatAttack> before = game->getCombat().getAttacks();
    if (game->getCombat().removePlayer(playerId)) {
        clearDroppedAttackers(game, ges, before, playerId, -1);
        sendChanged(game, ges);
    }
}

void reset(Server_Game *game, GameEventStorage &ges)
{
    CombatState &state = game->getCombat();
    if (!state.isActive()) {
        return;
    }
    state.clear();
    // Every attacking flag on every battlefield goes, declared or set by hand: a flag that outlives its
    // combat would carry into later turns.
    for (Server_AbstractPlayer *each : game->getPlayers()) {
        auto *player = qobject_cast<Server_Player *>(each);
        Server_CardZone *table = (player && !player->getConceded()) ? player->getZones().value(ZoneNames::TABLE) : nullptr;
        if (!table) {
            continue;
        }
        for (const Server_Card *card : table->getCards()) {
            if (card->getAttacking()) {
                setAttr(ges, player, card->getId(), AttrAttacking, "0");
            }
        }
    }
    sendChanged(game, ges);
}

void discard(Server_Game *game)
{
    game->getCombat().clear();
}

QString declareAttacker(Server_Game *game,
                        Server_Player *player,
                        const rules::CardScriptLibrary &library,
                        const Command_DeclareAttacker &cmd,
                        GameEventStorage &ges,
                        QString &cardName)
{
    CombatState &state = game->getCombat();
    const int playerId = player->getPlayerId();
    Server_CardZone *table = player->getZones().value(ZoneNames::TABLE);
    Server_Card *card = table ? table->getCard(cmd.card_id()) : nullptr;
    if (!card) {
        return QStringLiteral("that creature is not on your battlefield");
    }
    cardName = card->getFaceDown() ? QString() : card->getName();
    const QString name = nameOf(card);
    if (state.getAttackersConfirmed()) {
        return QStringLiteral("the attackers are confirmed; unconfirm them to change the declaration");
    }

    if (cmd.remove()) {
        const bool declared = state.removeAttack(playerId, card->getId());
        if (card->getAttacking()) {
            setAttr(ges, player, card->getId(), AttrAttacking, "0");
        }
        if (declared) {
            sendChanged(game, ges);
        }
        return {};
    }

    if (!cmd.force()) {
        if (game->getActivePlayer() != playerId) {
            return QStringLiteral("only the active player declares attackers");
        }
        if (game->getActivePhase() != DECLARE_ATTACKERS_PHASE) {
            return QStringLiteral("attackers are declared in the declare attackers step");
        }
        if (card->getTapped()) {
            return QStringLiteral("%1 is tapped").arg(name);
        }
        QStringList types;
        if (typesOf(library, card, types) && !types.contains(QStringLiteral("Creature"))) {
            return QStringLiteral("%1 is not a creature").arg(name);
        }
        if (hasKeyword(library, card, QStringLiteral("Defender"))) {
            return QStringLiteral("%1 has defender").arg(name);
        }
    }

    // The state can only hold a real defender, so these hold even when forced.
    Server_Player *defender = findLivePlayer(game, cmd.defender_player_id());
    if (!defender || defender == player) {
        return QStringLiteral("choose a player who is still in the game and isn't you to attack");
    }
    if (cmd.defender_card_id() != -1) {
        Server_CardZone *defenderTable = defender->getZones().value(ZoneNames::TABLE);
        const Server_Card *target = defenderTable ? defenderTable->getCard(cmd.defender_card_id()) : nullptr;
        if (!target) {
            return QStringLiteral("the attacked permanent is not on that player's battlefield");
        }
        if (!cmd.force()) {
            QStringList types;
            if (!typesOf(library, target, types)) {
                return QStringLiteral("can't tell whether %1 is a planeswalker or a battle").arg(nameOf(target));
            }
            if (!types.contains(QStringLiteral("Planeswalker")) && !types.contains(QStringLiteral("Battle"))) {
                return QStringLiteral("%1 is not a planeswalker or a battle").arg(nameOf(target));
            }
        }
    }

    CombatAttack attack;
    attack.attackerPlayerId = playerId;
    attack.attackerCardId = card->getId();
    attack.defenderPlayerId = defender->getPlayerId();
    attack.defenderCardId = cmd.defender_card_id();
    state.setAttack(attack);
    if (!card->getAttacking()) {
        setAttr(ges, player, card->getId(), AttrAttacking, "1");
    }
    sendChanged(game, ges);
    return {};
}

QString confirmCombat(Server_Game *game,
                      Server_Player *player,
                      const rules::CardScriptLibrary &library,
                      const Command_ConfirmCombat &cmd,
                      GameEventStorage &ges)
{
    CombatState &state = game->getCombat();
    const int playerId = player->getPlayerId();
    if (cmd.step() != Command_ConfirmCombat::ATTACKERS) {
        return QStringLiteral("confirming blockers is not supported yet");
    }
    if (game->getActivePlayer() != playerId) {
        return QStringLiteral("only the active player confirms the attackers");
    }
    Server_CardZone *table = player->getZones().value(ZoneNames::TABLE);

    if (cmd.unconfirm()) {
        if (!state.getAttackersConfirmed()) {
            return QStringLiteral("the attackers are not confirmed");
        }
        if (state.getBlockersConfirmed() || state.getDamageStep() != 0) {
            return QStringLiteral("blocks or damage already followed; the attackers can't be unconfirmed");
        }
        for (const auto &entry : state.getTappedByDeclare()) {
            Server_Player *owner = findLivePlayer(game, entry.first);
            Server_CardZone *ownerTable = owner ? owner->getZones().value(ZoneNames::TABLE) : nullptr;
            const Server_Card *card = ownerTable ? ownerTable->getCard(entry.second) : nullptr;
            if (card && card->getTapped()) {
                setAttr(ges, owner, entry.second, AttrTapped, "0");
            }
        }
        state.clearTappedByDeclare();
        state.setAttackersConfirmed(false);
        sendChanged(game, ges);
        return {};
    }

    if (state.getAttackersConfirmed()) {
        return QStringLiteral("the attackers are already confirmed");
    }
    if (game->getActivePhase() != DECLARE_ATTACKERS_PHASE) {
        return QStringLiteral("attackers are confirmed in the declare attackers step");
    }
    // Attackers tap as they are declared, except those with vigilance (and those already tapped).
    for (const CombatAttack &attack : state.getAttacks()) {
        const Server_Card *card = table ? table->getCard(attack.attackerCardId) : nullptr;
        if (!card || card->getTapped() || hasKeyword(library, card, QStringLiteral("Vigilance"))) {
            continue;
        }
        state.addTappedByDeclare(playerId, attack.attackerCardId);
        setAttr(ges, player, attack.attackerCardId, AttrTapped, "1");
    }
    state.setAttackersConfirmed(true);
    sendChanged(game, ges);
    return {};
}

} // namespace combat
