// ChangeZoneAll and SacrificeAll: the resolve side. The support side is libcockatrice/rules/effects/zone_all.cpp.
// Moves every card matching a selector from the battlefield or the graveyards to the battlefield, a graveyard,
// exile, a hand or (then shuffled) a library, chosen from the live zones when the spell resolves. Nothing is asked of
// the caster.

#include "../../server_response_containers.h"
#include "../defined_resolver.h"
#include "../effect_handler.h"
#include "../effect_support.h"
#include "../server_card.h"
#include "../server_card_effects.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_mutators.h"
#include "../server_player.h"
#include "../server_rules_support.h"
#include "exiled_with.h"

#include <QMap>

#include <libcockatrice/protocol/pb/command_move_card.pb.h>
#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/defined_spec.h>
#include <libcockatrice/rules/gap_report.h>
#include <libcockatrice/rules/replacement_spec.h>
#include <libcockatrice/rules/target_spec.h>
#include <libcockatrice/rules/valid_selector.h>
#include <libcockatrice/rules/zone_move_spec.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("ZoneAll");

/// Most cards one resolve moves; the rest are left for the players (design approach, principle 8).
constexpr int kMaxCards = 100;

/// One card to move: @p holder is whose zone it is in now (its controller on the battlefield, its owner in a
/// graveyard) and @p owner whose zone it goes to.
struct Move
{
    Server_Player *holder;
    Server_Player *owner;
    Server_Card *card;
};

bool isAura(const rules::CardFace *face)
{
    return face && face->types.split(QLatin1Char(' '), Qt::SkipEmptyParts).contains(QStringLiteral("Aura"));
}

class ZoneAllEffect : public PlannedEffect
{
public:
    ZoneAllEffect(QList<Move> _moves,
                  bool _fromBattlefield,
                  bool _gainControl,
                  bool _isSacrifice,
                  QString _destination,
                  int _omitted,
                  int _auras,
                  Server_Game *_game,
                  const rules::CardScriptLibrary *_library,
                  Server_Player *_caster,
                  QString _spellName)
        : moves(std::move(_moves)), fromBattlefield(_fromBattlefield), gainControl(_gainControl),
          isSacrifice(_isSacrifice), destination(std::move(_destination)), omitted(_omitted), auras(_auras),
          game(_game), library(_library), caster(_caster), spellName(std::move(_spellName))
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        if (fromBattlefield) {
            leaveBattlefield(ges, undoSteps);
        } else {
            leaveGraveyard(ges, undoSteps);
        }
        if (omitted > 0) {
            rules::reportGap(QStringLiteral("manual:capped"), QString::number(omitted)); // GAP-LOG-2
            Event_GameLogNotice notice;
            notice.set_notice_type(Event_GameLogNotice::ZONE_ALL_CAPPED);
            notice.set_card_name(spellName.toStdString());
            notice.set_value(omitted);
            notice.set_reason(QStringLiteral("stopped at %1 cards; %2 more left where they are for you to move by hand")
                                  .arg(kMaxCards)
                                  .arg(omitted)
                                  .toStdString());
            ges.enqueueGameEvent(notice, caster->getPlayerId());
        }
        if (auras > 0) {
            rules::reportGap(QStringLiteral("manual:aura-target"), QString::number(auras)); // GAP-LOG-2
            Event_GameLogNotice notice;
            notice.set_notice_type(Event_GameLogNotice::CARD_PARTIALLY_RESOLVED);
            notice.set_card_name(spellName.toStdString());
            notice.set_value(auras);
            notice.set_reason(QStringLiteral("%1 Aura card(s) need something to enchant and stay in the graveyard; "
                                             "put them onto the battlefield by hand")
                                  .arg(auras)
                                  .toStdString());
            ges.enqueueGameEvent(notice, caster->getPlayerId());
        }
    }

private:
    /// Same move as DestroyAll: one snapshot per card, a card controlled by someone else goes back to its owner's
    /// battlefield first, and the undo is the LeaveBattlefield undo (creaturedamage::undoLeaveStep).
    void leaveBattlefield(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps)
    {
        QMap<QPair<Server_Player *, Server_Player *>, QList<Server_Card *>> groups;
        QSet<QPair<int, int>> leavingSet;
        for (const Move &m : moves) {
            Server_CardZone *table = m.holder->getZones().value(ZoneNames::TABLE);
            if (!table || table->getCard(m.card->getId()) != m.card) {
                continue; // it left already (an earlier effect of the chain): skip, never refuse
            }
            groups[{m.holder, m.owner}].append(m.card);
            leavingSet.insert({m.holder->getPlayerId(), m.card->getId()});
        }
        ResolveUndoStep step;
        step.kind = ResolveUndoStep::Handler;
        step.handler = kFamily;
        step.playerId = caster->getPlayerId();
        step.data.insert(QStringLiteral("mode"), QStringLiteral("leave"));
        for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
            Server_Player *battlefield = it.key().first;
            Server_Player *owner = it.key().second;
            const int batchStart = step.leftBattlefield.size();
            for (Server_Card *permanent : it.value()) {
                if (isSacrifice && game && library) {
                    rules::CardFacts sacFacts = serverrules::factsOf(*library, permanent, true, false);
                    if (permanent->getFaceDown()) {
                        sacFacts.typesKnown = false;
                        sacFacts.types.clear();
                    }
                    game->noteSacrificed(battlefield->getPlayerId(), owner->getPlayerId(), sacFacts);
                }
                step.leftBattlefield.append(effectsupport::snapshotCard(permanent, battlefield->getPlayerId(),
                                                                        owner->getPlayerId(), destination, 0));
                for (Server_Card *attached : permanent->getAttachedCards()) {
                    if (attached->getZone() && attached->getZone()->getPlayer()) {
                        const int attOwner = attached->getZone()->getPlayer()->getPlayerId();
                        if (!leavingSet.contains({attOwner, attached->getId()})) {
                            step.detachedAttachments.append(
                                {attOwner, attached->getId(), battlefield->getPlayerId(), permanent->getId()});
                        }
                    }
                }
            }
            if (battlefield != owner) {
                effectsupport::moveCards(ges, battlefield, battlefield->getZones().value(ZoneNames::TABLE), it.value(),
                                         owner->getZones().value(ZoneNames::TABLE), 0);
            }
            effectsupport::moveCards(ges, owner, owner->getZones().value(ZoneNames::TABLE), it.value(),
                                     owner->getZones().value(destination), destination == ZoneNames::TABLE ? 0 : -1);
            for (int k = 0; k < it.value().size(); ++k) {
                ResolveSnapshotCard &snap = step.leftBattlefield[batchStart + k];
                if (!snap.wasToken) {
                    snap.movedCardId = it.value().at(k)->getId();
                }
            }
        }
        if (!step.leftBattlefield.isEmpty()) {
            undoSteps.append(step);
        }
    }

    /// Cards leaving a graveyard go to their owner's zone (or to the caster's battlefield when GainControl$ True).
    /// The undo step lists (owner id, id in the destination, slot in the graveyard) triples in move order.
    void leaveGraveyard(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps)
    {
        QVariantList moved;
        for (const Move &m : moves) {
            Server_CardZone *grave = m.owner->getZones().value(ZoneNames::GRAVE);
            Server_Player *destPlayer = gainControl ? caster : m.owner;
            Server_CardZone *to = destPlayer ? destPlayer->getZones().value(destination) : nullptr;
            if (!grave || !to || grave->getCard(m.card->getId()) != m.card) {
                continue;
            }
            const int slot = grave->getCards().indexOf(m.card);
            effectsupport::moveCards(ges, m.owner, grave, {m.card}, to, destination == ZoneNames::TABLE ? 0 : -1);
            moved << m.owner->getPlayerId() << m.card->getId() << slot;
        }
        if (moved.isEmpty()) {
            return;
        }
        ResolveUndoStep step;
        step.kind = ResolveUndoStep::Handler;
        step.handler = kFamily;
        step.playerId = caster->getPlayerId();
        step.data.insert(QStringLiteral("mode"), QStringLiteral("grave"));
        step.data.insert(QStringLiteral("cards"), moved);
        step.data.insert(QStringLiteral("zone"), destination);
        step.data.insert(QStringLiteral("gainControl"), gainControl);
        undoSteps.append(step);
    }

    QList<Move> moves;
    bool fromBattlefield;
    bool gainControl;
    bool isSacrifice;
    QString destination;
    int omitted;
    int auras;
    Server_Game *game;
    const rules::CardScriptLibrary *library;
    Server_Player *caster;
    QString spellName;
};

QString zoneNamed(rules::ZoneMoveSpec::Zone zone)
{
    using Zone = rules::ZoneMoveSpec::Zone;
    switch (zone) {
        case Zone::Graveyard:
            return ZoneNames::GRAVE;
        case Zone::Exile:
            return ZoneNames::EXILE;
        case Zone::Hand:
            return ZoneNames::HAND;
        case Zone::Battlefield:
            return ZoneNames::TABLE;
        case Zone::Library:
            return ZoneNames::DECK;
        default:
            return {};
    }
}

/// "Shuffle your ... into your library" shuffles even when nothing was there to move: true when every
/// alternative of @p valid names only the caster's cards.
bool onlyCastersCards(const QString &valid, bool fromBattlefield)
{
    for (const QString &part : valid.split(QLatin1Char(','))) {
        if (!part.contains(QLatin1String("YouOwn")) && (fromBattlefield || !part.contains(QLatin1String("YouCtrl")))) {
            return false;
        }
    }
    return true;
}

class ZoneAllHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("ChangeZoneAll"), QStringLiteral("SacrificeAll")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        return effecthandlers::planRecordingExile(link, ctx, out, [&] { return planMoveAll(link, ctx, out); });
    }

    static QString planMoveAll(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out)
    {
        // STAPLES-1: ChangeZoneAll with `ValidTgts$ Player` acts on the targeted player's graveyard only (Bojuka Bog).
        const bool playerTargeted = link.api == QLatin1String("ChangeZoneAll") && link.has(QStringLiteral("ValidTgts"));
        if (playerTargeted) {
            const rules::TargetSpec tspec = rules::TargetSpec::parse(link.param(QStringLiteral("ValidTgts")));
            if (tspec.players == rules::TargetSpec::None || tspec.hasCards || !tspec.isSupported()) {
                return QStringLiteral("this ChangeZoneAll target is not resolved by the server yet");
            }
            if (!ctx.targeted || !ctx.targetPlayer || ctx.targetCard) {
                return QStringLiteral("ChangeZoneAll needs a targeted player; target one, or resolve it by hand");
            }
            if (tspec.players == rules::TargetSpec::OpponentsOnly && ctx.targetPlayer == ctx.caster) {
                return QStringLiteral("ChangeZoneAll needs an opponent as its target");
            }
        } else if (ctx.targeted) {
            return QStringLiteral("%1 with a target is not resolved by the server yet").arg(link.api);
        }
        QString valid;
        bool onlyCasterControlled = false;
        bool useDefined = false;
        QList<QPair<Server_Player *, Server_Card *>> definedCards;
        bool fromBattlefield = true;
        bool gainControl = false;
        QString destination = ZoneNames::GRAVE;
        if (link.api == QLatin1String("SacrificeAll")) {
            valid = link.param(QStringLiteral("ValidCards"));
            // Controller$ You: only the caster's own permanents (SACRIFICE-PARAMS; the checker admits no other form).
            onlyCasterControlled = link.param(QStringLiteral("Controller")).trimmed() == QLatin1String("You");
            if (link.has(QStringLiteral("Defined"))) {
                const rules::DefinedSpec defined = rules::DefinedSpec::parse(link.param(QStringLiteral("Defined")));
                if (!defined.isSupported() || link.has(QStringLiteral("ValidCards"))) {
                    return QStringLiteral("this SacrificeAll is not resolved by the server yet");
                }
                QList<EffectTarget> named;
                if (const QString reason = definedresolver::resolveCards(defined, ctx, ZoneNames::TABLE, named);
                    !reason.isEmpty()) {
                    return reason;
                }
                for (const EffectTarget &each : named) {
                    definedCards.append({each.controller, each.card});
                }
                useDefined = true;
            }
        } else {
            const rules::ZoneMoveSpec spec = rules::ZoneMoveSpec::parse(link);
            destination = zoneNamed(spec.destination);
            // ZoneMoveSpec reads Shuffle$ for ChangeZone only. A library is only entered when it is shuffled after.
            QStringList unsupported = spec.unsupported;
            unsupported.removeAll(QStringLiteral("zone-param:Shuffle"));
            const bool shuffle = link.param(QStringLiteral("Shuffle")).trimmed() == QLatin1String("True");
            if (shuffle != (destination == ZoneNames::DECK)) {
                return QStringLiteral("this ChangeZoneAll is not resolved by the server yet");
            }
            if (!unsupported.isEmpty() || spec.origins.size() != 1 || destination.isEmpty()) {
                return QStringLiteral("this ChangeZoneAll is not resolved by the server yet");
            }
            fromBattlefield = spec.origins.first() == rules::ZoneMoveSpec::Zone::Battlefield;
            if ((!fromBattlefield && spec.origins.first() != rules::ZoneMoveSpec::Zone::Graveyard) ||
                (playerTargeted && fromBattlefield)) {
                return QStringLiteral("this ChangeZoneAll is not resolved by the server yet");
            }
            if (spec.gainControl && (fromBattlefield || destination != ZoneNames::TABLE)) {
                return QStringLiteral("this ChangeZoneAll is not resolved by the server yet");
            }
            gainControl = spec.gainControl;
            valid = spec.changeType;
        }
        const rules::ValidSelector selector =
            rules::ValidSelector::parse(valid.isEmpty() ? QStringLiteral("Card") : valid, true);
        // VALID-SELECTOR-EXT: cmcLEX style tests read X from the ability's SVar.
        std::optional<int> selectorX;
        if (selector.usesX()) {
            int xv = 0;
            if (!effectsupport::evalAmount(QStringLiteral("X"), ctx, &xv)) {
                return QStringLiteral("ChangeZoneAll can't work out X for %1; resolve it by hand").arg(valid);
            }
            selectorX = xv;
        }
        const QString originName = fromBattlefield ? QStringLiteral("Battlefield") : QStringLiteral("Graveyard");
        const QString destinationName = effectsupport::forgeZone(destination);

        QList<Move> moves;
        int omitted = 0;
        int auras = 0;
        const QList<Server_Player *> scanned = playerTargeted ? QList<Server_Player *>{ctx.targetPlayer} : ctx.players;
        // Every (holder, card) the link looks at: the Defined$ cards, else each card of the scanned zones.
        QList<QPair<Server_Player *, Server_Card *>> pool;
        if (useDefined) {
            pool = definedCards;
        } else {
            for (Server_Player *p : scanned) {
                Server_CardZone *zone = p->getZones().value(fromBattlefield ? ZoneNames::TABLE : ZoneNames::GRAVE);
                for (Server_Card *card : zone ? zone->getCards() : QList<Server_Card *>()) {
                    pool.append({p, card});
                }
            }
        }
        for (const auto &entry : pool) {
            Server_Player *p = entry.first;
            Server_Card *card = entry.second;
            {
                if (onlyCasterControlled && p != ctx.caster) {
                    continue;
                }
                if (!serverrules::exists(card)) {
                    continue; // PHASING: it does not exist
                }
                rules::CardFacts facts = serverrules::factsOf(
                    *ctx.library, card, p == ctx.caster, ctx.sourcePermanent && card == ctx.sourcePermanent,
                    ctx.sourcePermanent && ctx.sourcePermanent->getParentCard() == card);
                if (!fromBattlefield) {
                    facts.ownerKnown = true; // a graveyard is its owner's
                    facts.youOwn = p == ctx.caster;
                }
                facts.xValue = selectorX;
                // `Card.IsRemembered`: what this resolve remembered (e.g. each player's ChooseCard in a RepeatEach).
                facts.rememberedKnown = ctx.remembered && ctx.remembered->produced;
                facts.isRemembered = facts.rememberedKnown && ctx.remembered->cards.contains(card);
                const rules::Match m = useDefined ? rules::Match::Yes : selector.matches(facts);
                if (m == rules::Match::Unknown) {
                    return QStringLiteral("can't tell whether %1 is %2; resolve it by hand").arg(nameOf(card), valid);
                }
                if (m != rules::Match::Yes) {
                    continue;
                }
                if (destination == ZoneNames::TABLE && isAura(serverrules::faceOf(*ctx.library, card))) {
                    ++auras; // it needs a host chosen on entry: left for the players
                    continue;
                }
                if (const Server_Card *replacer =
                        effectsupport::blockingReplacer(*ctx.library, ctx.players, rules::ReplacementSpec::MoveEvent,
                                                        card, originName, destinationName)) {
                    return QStringLiteral("%1 changes where cards go; resolve it by hand").arg(nameOf(replacer));
                }
                if (fromBattlefield && ctx.isLeaving && ctx.isLeaving(card)) {
                    return QStringLiteral("%1 would leave the battlefield twice; resolve it by hand").arg(nameOf(card));
                }
                Server_Player *owner = p;
                if (fromBattlefield) {
                    const QString reason = effectsupport::findOwner(ctx.game, card, p, owner);
                    if (!reason.isEmpty()) {
                        return reason;
                    }
                }
                if (moves.size() >= kMaxCards) {
                    ++omitted;
                    continue;
                }
                if (fromBattlefield && ctx.markLeaving) {
                    ctx.markLeaving(card);
                }
                moves.append({p, owner, card});
            }
        }
        if (link.api == QLatin1String("ChangeZoneAll") && ctx.remembered &&
            link.param(QStringLiteral("RememberChanged")).trimmed() == QLatin1String("True")) {
            // RememberChanged$: the cards this link moves (not the capped or Aura ones left behind), even if none.
            for (const Move &m : moves) {
                ctx.remembered->cards.append(m.card);
            }
            ctx.remembered->produced = true;
        }
        const bool isSacrifice = link.api == QLatin1String("SacrificeAll");
        out.effects.append(std::make_shared<ZoneAllEffect>(moves, fromBattlefield, gainControl, isSacrifice,
                                                           destination, omitted, auras, ctx.game, ctx.library,
                                                           ctx.caster, ctx.spell ? ctx.spell->getName() : QString()));
        if (destination == ZoneNames::DECK) {
            // Each owner of a moved card shuffles once, as do the targeted player and a caster moving their own.
            QList<Server_Player *> shuffled;
            if (playerTargeted) {
                shuffled.append(ctx.targetPlayer);
            } else if (onlyCastersCards(valid, fromBattlefield)) {
                shuffled.append(ctx.caster);
            }
            for (const Move &m : moves) {
                if (!shuffled.contains(m.owner)) {
                    shuffled.append(m.owner);
                }
            }
            for (Server_Player *who : shuffled) {
                out.effects.append(effecthandlers::makeShuffleEffect(who));
            }
        }
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        if (step.data.value(QStringLiteral("mode")).toString() == QLatin1String("leave")) {
            return creaturedamage::checkLeaveStep(game, step);
        }
        const QVariantList cards = step.data.value(QStringLiteral("cards")).toList();
        const QString zoneName = step.data.value(QStringLiteral("zone")).toString();
        const bool gainControl = step.data.value(QStringLiteral("gainControl")).toBool();
        Server_Player *holder = gainControl ? findLivePlayer(game, step.playerId) : nullptr;
        if (gainControl && (!holder || !holder->getZones().value(zoneName))) {
            return QStringLiteral("a player's zones are no longer available");
        }
        for (int i = 0; i + 2 < cards.size(); i += 3) {
            Server_Player *owner = findLivePlayer(game, cards[i].toInt());
            Server_Player *zonePlayer = gainControl ? holder : owner;
            Server_CardZone *zone = zonePlayer ? zonePlayer->getZones().value(zoneName) : nullptr;
            if (!owner || !zone || !owner->getZones().value(ZoneNames::GRAVE) ||
                (gainControl && holder != owner && !owner->getZones().value(ZoneNames::TABLE))) {
                return QStringLiteral("a player's zones are no longer available");
            }
            const Server_Card *card = zone->getCard(cards[i + 1].toInt());
            if (!card) {
                return QStringLiteral("a card the spell moved is no longer in %1's %2")
                    .arg(zonePlayer->getPlayerName(), zoneName);
            }
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges) const override
    {
        if (step.data.value(QStringLiteral("mode")).toString() == QLatin1String("leave")) {
            creaturedamage::undoLeaveStep(game, step, ges);
            return;
        }
        const QVariantList cards = step.data.value(QStringLiteral("cards")).toList();
        const QString zoneName = step.data.value(QStringLiteral("zone")).toString();
        const bool gainControl = step.data.value(QStringLiteral("gainControl")).toBool();
        Server_Player *holder = gainControl ? findLivePlayer(game, step.playerId) : nullptr;
        for (int i = static_cast<int>(cards.size()) - 3; i >= 0; i -= 3) {
            Server_Player *owner = findLivePlayer(game, cards[i].toInt());
            Server_CardZone *fromZone = (gainControl ? holder : owner)->getZones().value(zoneName);
            Server_CardZone *grave = owner->getZones().value(ZoneNames::GRAVE);
            Server_Card *card = fromZone->getCard(cards[i + 1].toInt());
            if (!card) {
                continue;
            }
            if (gainControl && holder != owner) {
                Server_CardZone *ownerTable = owner->getZones().value(ZoneNames::TABLE);
                effectsupport::moveCards(ges, holder, fromZone, {card}, ownerTable, 0);
                fromZone = ownerTable;
            }
            CardToMove back;
            back.set_card_id(card->getId());
            mutators::moveCard(owner, ges, fromZone, {&back}, grave,
                               qMin(cards[i + 2].toInt(), static_cast<int>(grave->getCards().size())), 0, false);
        }
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeZoneAllHandler()
{
    return std::make_shared<ZoneAllHandler>();
}
