#include "server_combat_restrictions.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_effect_statics.h"
#include "server_game.h"
#include "server_player.h"
#include "server_rules_support.h"

#include <QSet>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/combat_restriction.h>
#include <libcockatrice/utility/zone_names.h>

namespace
{

QString describeCost(const rules::Cost &cost)
{
    QStringList parts;
    for (const rules::ManaShard &shard : cost.mana.shards) {
        parts.append(QLatin1Char('{') + shard.text + QLatin1Char('}'));
    }
    if (cost.tap) {
        parts.append(QStringLiteral("{T}"));
    }
    for (const rules::CostPart &part : cost.parts) {
        parts.append(part.raw);
    }
    return parts.join(QLatin1Char(' '));
}

struct Context
{
    Server_Game *game;
    const rules::CardScriptLibrary &library;
    QList<CombatIssue> issues;
    int total = 0;

    void add(int playerId, int cardId, const QString &reason)
    {
        ++total;
        if (issues.size() < COMBAT_RESTRICTION_ISSUE_CAP) {
            issues.append({playerId, cardId, reason});
        }
    }
};

Server_Card *cardOf(Server_Game *game, int playerId, int cardId)
{
    const auto participants = game->getPlayers();
    auto *player = qobject_cast<Server_Player *>(participants.value(playerId, nullptr));
    const Server_CardZone *table = player ? player->getZones().value(ZoneNames::TABLE) : nullptr;
    return table ? const_cast<Server_CardZone *>(table)->getCard(cardId) : nullptr;
}

/// Whether @p selector says yes for @p card as seen from the source's controller; unknown counts as no.
bool matches(Context &ctx,
             const rules::ValidSelector &selector,
             const Server_Card *card,
             const Server_Card *source,
             int cardPlayerId,
             int sourcePlayerId,
             const serverrules::EffectStaticSource *effect = nullptr)
{
    rules::CardFacts facts = serverrules::factsOf(ctx.library, card, cardPlayerId == sourcePlayerId,
                                                  card == source, source->getParentCard() == card, source);
    if (effect) {
        serverrules::markRemembered(facts, *effect, card);
    }
    return selector.matches(facts) == rules::Match::Yes;
}

/// Whether @p attack's defender matches @p restriction's Target$ filter (as seen from @p controllerId).
bool defenderMatches(Context &ctx,
                     const rules::CombatRestriction &restriction,
                     const CombatAttack &attack,
                     int controllerId)
{
    using R = rules::CombatRestriction;
    if (restriction.defenderMask == R::AnyDefender) {
        return true;
    }
    if (attack.defenderPlayerId != controllerId) {
        return false;
    }
    if (attack.defenderCardId < 0) {
        return (restriction.defenderMask & R::ControllerPlayer) != 0;
    }
    if ((restriction.defenderMask & R::ControllerPermanent) != 0) {
        return true;
    }
    if ((restriction.defenderMask & R::ControllerPlaneswalker) != 0) {
        const Server_Card *defenderCard = cardOf(ctx.game, attack.defenderPlayerId, attack.defenderCardId);
        if (!defenderCard || defenderCard->getFaceDown()) {
            return false;
        }
        const rules::CardFacts facts = serverrules::factsOf(ctx.library, defenderCard, true, false);
        return facts.typesKnown && facts.types.contains(QStringLiteral("Planeswalker"));
    }
    return false;
}

QString nameOf(const Server_Card *card)
{
    return card->getName();
}

} // namespace

QList<CombatIssue> combatRestrictionIssues(Server_Game *game,
                                           const rules::CardScriptLibrary &library,
                                           const QList<CombatAttack> &attacks,
                                           bool blockersDeclared)
{
    Context ctx{game, library, {}, 0};
    if (!game->getAutomateCardEffects()) {
        return {};
    }
    const int activePlayer = game->getActivePlayer();

    // Keywords granted by statics the server couldn't fully evaluate (KW-S2b's `unknown`): the creature's
    // combat abilities may be incomplete, so say so once per creature.
    QSet<QPair<int, int>> reportedUnknown;
    const auto checkUnknown = [&](int playerId, int cardId) {
        const Server_Card *card = cardOf(game, playerId, cardId);
        if (!card || reportedUnknown.contains({playerId, cardId})) {
            return;
        }
        reportedUnknown.insert({playerId, cardId});
        bool unknown = false;
        combatKeywordsOf(library, card, &unknown);
        if (unknown) {
            ctx.add(playerId, cardId,
                    QStringLiteral("a static that grants keywords to %1 can't be evaluated; check its combat abilities by hand")
                        .arg(nameOf(card)));
        }
    };
    for (const CombatAttack &attack : attacks) {
        checkUnknown(attack.attackerPlayerId, attack.attackerCardId);
        for (const auto &[blockerPlayerId, blockerCardId] : attack.blockers) {
            checkUnknown(blockerPlayerId, blockerCardId);
        }
    }

    // The statics of every face-up permanent, then those of each Effect that lasts until end of turn (FX-S1).
    struct Holder
    {
        Server_Player *controller;
        const Server_Card *source;
        QList<rules::ScriptAbility> statics;
        bool fromEffect;
        const serverrules::EffectStaticSource *effect = nullptr; ///< FX-S4: what `IsRemembered` reads
    };
    QList<Holder> holders;
    for (Server_Player *controller : serverrules::livePlayers(game)) {
        const Server_CardZone *table = controller->getZones().value(ZoneNames::TABLE);
        if (!table) {
            continue;
        }
        for (const Server_Card *source : table->getCards()) {
            const rules::CardFace *face = source->getFaceDown() ? nullptr : serverrules::faceOf(library, source);
            if (face) {
                holders.append({controller, source, face->statics, false});
            }
        }
    }
    const QList<serverrules::EffectStaticSource> effectSources = serverrules::effectStaticSources(game, library);
    for (const serverrules::EffectStaticSource &effect : effectSources) {
        holders.append({effect.controller, effect.card, {effect.ability}, true, &effect});
    }
    {
        for (const Holder &holder : holders) {
            Server_Player *controller = holder.controller;
            const Server_Card *source = holder.source;
            const int controllerId = controller->getPlayerId();
            for (const rules::ScriptAbility &ability : holder.statics) {
                const rules::CombatRestriction restriction = rules::CombatRestriction::parse(ability);
                if (restriction.kind != rules::CombatRestriction::None && !restriction.isSupported()) {
                    if (holder.fromEffect) {
                        continue; // the Effect handler never takes such a static; it is not on the battlefield to name
                    }
                    // A condition, Target$ or other detail the server can't evaluate: never applied, shown as manual.
                    if (!attacks.isEmpty() && restriction.kind != rules::CombatRestriction::IgnoreDefender) {
                        ctx.add(controllerId, source->getId(),
                                QStringLiteral("%1 has a %2 static the server can't evaluate; apply it by hand")
                                    .arg(nameOf(source), ability.api));
                    }
                    continue;
                }
                if (!restriction.isSupported()) {
                    continue;
                }
                using R = rules::CombatRestriction;
                for (const CombatAttack &attack : attacks) {
                    const Server_Card *attacker = cardOf(game, attack.attackerPlayerId, attack.attackerCardId);
                    const bool attackerMatches =
                        attacker && restriction.kind != R::CantBlock && restriction.kind != R::MustAttack &&
                        matches(ctx, restriction.attacker, attacker, source, attack.attackerPlayerId, controllerId, holder.effect);
                    switch (restriction.kind) {
                        case R::CantAttack:
                            if (attackerMatches && defenderMatches(ctx, restriction, attack, controllerId)) {
                                ctx.add(attack.attackerPlayerId, attack.attackerCardId,
                                        QStringLiteral("%1 can't attack because of %2")
                                            .arg(nameOf(attacker), nameOf(source)));
                            }
                            if (restriction.alsoCantBlock) {
                                // `CantAttack,CantBlock`: the same creatures can't block either.
                                for (const auto &[blockerPlayerId, blockerCardId] : attack.blockers) {
                                    const Server_Card *blocker = cardOf(game, blockerPlayerId, blockerCardId);
                                    if (blocker && matches(ctx, restriction.blocker, blocker, source, blockerPlayerId,
                                                           controllerId, holder.effect)) {
                                        ctx.add(blockerPlayerId, blockerCardId,
                                                QStringLiteral("%1 can't block because of %2")
                                                    .arg(nameOf(blocker), nameOf(source)));
                                    }
                                }
                            }
                            break;
                        case R::AttackCost:
                            if (attackerMatches && defenderMatches(ctx, restriction, attack, controllerId)) {
                                ctx.add(attack.attackerPlayerId, attack.attackerCardId,
                                        QStringLiteral("pay %1 to attack with %2 (%3)")
                                            .arg(describeCost(restriction.cost), nameOf(attacker), nameOf(source)));
                            }
                            break;
                        case R::CantBeBlocked:
                            if (attackerMatches) {
                                for (const auto &[blockerPlayerId, blockerCardId] : attack.blockers) {
                                    const Server_Card *blocker = cardOf(game, blockerPlayerId, blockerCardId);
                                    if (blocker && matches(ctx, restriction.blocker, blocker, source,
                                                           blockerPlayerId, controllerId, holder.effect)) {
                                        ctx.add(blockerPlayerId, blockerCardId,
                                                QStringLiteral("%1 can't block %2 because of %3")
                                                    .arg(nameOf(blocker), nameOf(attacker), nameOf(source)));
                                    }
                                }
                            }
                            break;
                        case R::CantBlock:
                            for (const auto &[blockerPlayerId, blockerCardId] : attack.blockers) {
                                const Server_Card *blocker = cardOf(game, blockerPlayerId, blockerCardId);
                                if (blocker && matches(ctx, restriction.blocker, blocker, source, blockerPlayerId,
                                                       controllerId, holder.effect)) {
                                    ctx.add(blockerPlayerId, blockerCardId,
                                            QStringLiteral("%1 can't block because of %2")
                                                .arg(nameOf(blocker), nameOf(source)));
                                }
                            }
                            break;
                        case R::BlockerCount: {
                            const int count = int(attack.blockers.size());
                            if (attackerMatches && blockersDeclared && count > 0 &&
                                ((restriction.hasMin && count < restriction.minBlockers) ||
                                 (restriction.hasMax && count > restriction.maxBlockers))) {
                                ctx.add(attack.attackerPlayerId, attack.attackerCardId,
                                        QStringLiteral("%1 is blocked by %2 creature(s) but %3 needs %4")
                                            .arg(nameOf(attacker))
                                            .arg(count)
                                            .arg(nameOf(source))
                                            .arg(restriction.hasMin && restriction.hasMax
                                                     ? QStringLiteral("%1 to %2")
                                                           .arg(restriction.minBlockers)
                                                           .arg(restriction.maxBlockers)
                                                 : restriction.hasMin
                                                     ? QStringLiteral("at least %1").arg(restriction.minBlockers)
                                                     : QStringLiteral("at most %1").arg(restriction.maxBlockers)));
                            }
                            break;
                        }
                        default:
                            break;
                    }
                }

                if (restriction.kind == R::MustAttack && !attacks.isEmpty()) {
                    QSet<QPair<int, int>> declared;
                    for (const CombatAttack &attack : attacks) {
                        declared.insert({attack.attackerPlayerId, attack.attackerCardId});
                    }
                    for (Server_Player *candidatePlayer : serverrules::livePlayers(game)) {
                        if (candidatePlayer->getPlayerId() != activePlayer) {
                            continue;
                        }
                        const Server_CardZone *candidateTable = candidatePlayer->getZones().value(ZoneNames::TABLE);
                        if (!candidateTable) {
                            continue;
                        }
                        for (const Server_Card *candidate : candidateTable->getCards()) {
                            if (candidate->getTapped() || candidate->getFaceDown() ||
                                declared.contains({activePlayer, candidate->getId()}) ||
                                !matches(ctx, restriction.attacker, candidate, source, activePlayer, controllerId, holder.effect)) {
                                continue;
                            }
                            ctx.add(activePlayer, candidate->getId(),
                                    QStringLiteral("%1 must attack if able because of %2")
                                        .arg(nameOf(candidate), nameOf(source)));
                        }
                    }
                }
            }
        }
    }

    if (ctx.total > ctx.issues.size()) {
        ctx.issues.append({-1, -1, QStringLiteral("%1 more combat restrictions not shown").arg(ctx.total - ctx.issues.size())});
    }
    return ctx.issues;
}
