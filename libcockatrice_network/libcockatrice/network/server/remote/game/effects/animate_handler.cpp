// Animate: the resolve side. The support side is libcockatrice/rules/effects/animate.cpp.
//
// An Animate until end of turn (or, with Duration$ Permanent, until the permanent leaves the battlefield) is an
// EndOfTurnBuff on one permanent; AnimateAll adds one such buff to every matching permanent on every battlefield,
// planned from the live board at resolve and undone as one unit (set power and toughness, added types, granted
// keywords). Server_Game keeps it with the other buffs, so the turn-ended hook clears it, a card leaving the
// battlefield drops it, and undoing the resolve removes it. The P/T compute reads the set P/T as the base (layer 7b),
// factsOf adds the types, and combat reads the keywords. Generic over every card: the numbers and types come from the
// link and no card name is looked at. Colours (layer 5) and removed types (layer 4) ride the same buff;
// UntilHostLeavesPlay and abilities stay manual (rules::AnimateSpec lists them in `unsupported`).

#include "../defined_resolver.h"
#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include <libcockatrice/rules/animate_spec.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/defined_spec.h>
#include <libcockatrice/utility/zone_names.h>
#include <optional>

namespace effecthandlers
{
std::shared_ptr<const EffectHandler> makePermanentCreatureHandler();
} // namespace effecthandlers

using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("Animate");

class AnimateEffect : public PlannedEffect
{
public:
    AnimateEffect(Server_Game *_game, const QList<EndOfTurnBuff> &_buffs, Server_Card *_chooser = nullptr)
        : game(_game), buffs(_buffs), chooser(_chooser)
    {
    }

    void execute(GameEventStorage &, QList<ResolveUndoStep> &undoSteps) override
    {
        // `Types$ ChosenType`: the Choose link before this one has stored the type by now (links execute in order).
        // No stored type: nothing to become, so the animation does nothing at all.
        if (buffs.first().chosenType) {
            const QString type = chooser ? chooser->getChosenType() : QString();
            if (type.isEmpty()) {
                return;
            }
            for (EndOfTurnBuff &buff : buffs) {
                buff.addTypes.append(type);
                buff.chosenType = false;
            }
        }
        game->addEotBuffs(buffs);
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        undoStep.playerId = buffs.first().targetPlayerId;
        undoStep.cardId = buffs.first().targetCardId;
        undoStep.addedBuffs = buffs;
        undoSteps.append(undoStep);
    }

private:
    Server_Game *game;
    QList<EndOfTurnBuff> buffs;
    Server_Card *chooser;
};

constexpr int kMaxAnimated = 200;

class AnimateHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("Animate"), QStringLiteral("AnimateAll")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        const rules::CardFace *spellFace =
            ctx.spell && ctx.library ? serverrules::faceOf(*ctx.library, ctx.spell) : nullptr;
        const QMap<QString, QString> *svars = ctx.svars ? ctx.svars : spellFace ? &spellFace->svars : nullptr;
        static const QMap<QString, QString> none;
        const rules::AnimateSpec spec = rules::AnimateSpec::parse(link, svars ? *svars : none);
        if (!spec.isSupported() || spec.duration == rules::AnimateSpec::UntilHostLeavesPlay ||
            (spec.powerIsExpr && spec.powerExpr.usesTarget()) ||
            (spec.toughnessIsExpr && spec.toughnessExpr.usesTarget()) || spec.hasPower != spec.hasToughness) {
            return QStringLiteral("this Animate is applied by hand");
        }
        // The permanents to animate: (controller, card).
        QList<QPair<Server_AbstractPlayer *, Server_Card *>> chosen;
        if (spec.all) {
            if (ctx.targeted || !ctx.library) {
                return QStringLiteral("this AnimateAll is applied by hand");
            }
            for (Server_Player *p : ctx.players) {
                Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
                for (Server_Card *permanent : table ? table->getCards() : QList<Server_Card *>()) {
                    if (permanent->getFaceDown() || (ctx.isLeaving && ctx.isLeaving(permanent))) {
                        continue;
                    }
                    const rules::Match m = spec.validCards.matches(
                        serverrules::factsOf(*ctx.library, permanent, p == ctx.caster,
                                             ctx.sourcePermanent && permanent == ctx.sourcePermanent,
                                             ctx.sourcePermanent && ctx.sourcePermanent->getParentCard() == permanent));
                    if (m == rules::Match::Unknown) {
                        return QStringLiteral("can't tell whether %1 matches; animate by hand").arg(nameOf(permanent));
                    }
                    if (m == rules::Match::Yes) {
                        chosen.append({p, permanent});
                    }
                }
            }
            if (chosen.isEmpty()) {
                return QStringLiteral("no permanent matches; nothing to animate");
            }
            if (chosen.size() > kMaxAnimated) {
                return QStringLiteral("more than %1 permanents match; animate them by hand").arg(kMaxAnimated);
            }
        } else {
            Server_Card *card = nullptr;
            Server_AbstractPlayer *controller = nullptr;
            if (spec.hasTargets) {
                if (!ctx.targeted || !ctx.targetCard || ctx.targetZone != ZoneNames::TABLE) {
                    return QStringLiteral("this effect needs a permanent as its target");
                }
                card = ctx.targetCard;
                controller = ctx.targetController;
            } else if (spec.defineTargeted) {
                // The permanent an earlier link of the chain targeted (a Pump's, say).
                QList<EffectTarget> named;
                if (const QString reason = definedresolver::resolveCards(
                        rules::DefinedSpec::parse(QStringLiteral("Targeted")), ctx, ZoneNames::TABLE, named);
                    !reason.isEmpty()) {
                    return reason;
                }
                if (named.size() != 1) {
                    return QStringLiteral("this Animate needs one permanent; animate it by hand");
                }
                card = named.first().card;
                controller = named.first().controller;
            } else {
                card = ctx.sourcePermanent;
                if (!card || !card->getZone() || card->getZone()->getName() != ZoneNames::TABLE) {
                    return QStringLiteral("the permanent to animate is not on the battlefield; do it by hand");
                }
                controller = card->getZone()->getPlayer();
            }
            if (!card || !controller || (ctx.isLeaving && ctx.isLeaving(card))) {
                return QStringLiteral("%1 is leaving the battlefield; animate it by hand")
                    .arg(card ? nameOf(card) : QString());
            }
            chosen.append({controller, card});
        }
        EndOfTurnBuff buff;
        buff.sourceName = ctx.spell && !ctx.spell->getFaceDown() ? ctx.spell->getName() : QString();
        buff.addKeywords = spec.keywords;
        buff.removeKeywords = spec.removeKeywords;
        buff.addTypes = spec.types + spec.subTypes;
        buff.permanent = spec.duration == rules::AnimateSpec::Permanent;
        buff.removeCardTypes = spec.removeCardTypes;
        buff.removeSubTypes = spec.removeSubTypes;
        buff.removeCreatureTypes = spec.removeCreatureTypes;
        buff.removeLandTypes = spec.removeLandTypes;
        buff.allCreatureTypes = spec.addAllCreatureTypes;
        if (spec.chosenType) {
            if (!ctx.sourcePermanent) {
                return QStringLiteral("no permanent holds the chosen type; animate by hand");
            }
            buff.chosenType = true;
        }
        buff.changesColors = !spec.colors.isEmpty() || spec.overwriteColors;
        buff.overwriteColors = spec.overwriteColors;
        for (const QString &color : spec.colors) {
            if (color != QLatin1String("Colorless") && !buff.colors.contains(color)) {
                buff.colors.append(color);
            }
        }
        if (spec.duration == rules::AnimateSpec::UntilYourNextTurn) {
            if (!ctx.caster) {
                return QStringLiteral("nobody controls this animation; apply it by hand");
            }
            buff.untilControllerId = ctx.caster->getPlayerId();
        }
        if (!spec.triggers.isEmpty() || !spec.abilities.isEmpty()) {
            // The triggers and abilities are SVars of the face that granted them; the offer is a token of that card.
            if (!ctx.spell || ctx.spell->getFaceDown() || !ctx.spell->getActiveFace().isEmpty()) {
                return QStringLiteral(
                    "this Animate grants abilities from a card the server can't name; apply it by hand");
            }
            buff.addTriggers = spec.triggers;
            buff.addAbilities = spec.abilities; // CONT-GRANTS-5: grantedAbilitiesOf derives them from the buff
            buff.grantProviderId = ctx.spell->getProviderId();
        }
        if (spec.hasPower) {
            std::optional<int> power = spec.powerIsExpr ? std::nullopt : std::optional<int>(spec.power);
            std::optional<int> toughness = spec.toughnessIsExpr ? std::nullopt : std::optional<int>(spec.toughness);
            if ((spec.powerIsExpr || spec.toughnessIsExpr) && ctx.library) {
                const rules::BoardView board =
                    serverrules::buildBoard(ctx.players, *ctx.library, ctx.caster, ctx.sourcePermanent, false);
                if (spec.powerIsExpr) {
                    power = spec.powerExpr.evaluate(board);
                }
                if (spec.toughnessIsExpr) {
                    toughness = spec.toughnessExpr.evaluate(board);
                }
            }
            if (!power || !toughness) {
                return QStringLiteral("this animation's power or toughness can't be worked out; apply it by hand");
            }
            buff.setsPT = true;
            buff.setPower = *power;
            buff.setToughness = *toughness;
        }
        QList<EndOfTurnBuff> buffs;
        for (const auto &entry : chosen) {
            EndOfTurnBuff one = buff;
            one.targetPlayerId = entry.first->getPlayerId();
            one.targetCardId = entry.second->getId();
            buffs.append(one);
        }
        out.effects.append(
            std::make_shared<AnimateEffect>(ctx.game, buffs, spec.chosenType ? ctx.sourcePermanent : nullptr));
        return {};
    }

    QString checkUndo(Server_Game *, const ResolveUndoStep &) const override
    {
        return {}; // an animation that already ended with the turn leaves nothing to take back
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &) const override
    {
        game->removeEotBuffs(step.addedBuffs);
    }
};

class PermanentCreatureEffect : public PlannedEffect
{
public:
    PermanentCreatureEffect(Server_Game *_game, Server_Player *_caster, Server_Card *_spell)
        : game(_game), caster(_caster), spell(_spell)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        effecthandlers::enterPermanentSpell(game, caster, spell, ges, undoSteps); // undone by PermanentEnters
    }

private:
    Server_Game *game;
    Server_Player *caster;
    Server_Card *spell;
};

/// `SP$ PermanentCreature`: Resolve puts the creature spell onto the battlefield (its costs were paid on casting).
class PermanentCreatureHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return QStringLiteral("PermanentCreature");
    }

    QStringList apis() const override
    {
        return {QStringLiteral("PermanentCreature")};
    }

    QString plan(const rules::ScriptAbility &, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        if (!ctx.caster || !ctx.spell || ctx.spell->getDestroyOnZoneChange()) {
            return QStringLiteral("a copy of a permanent spell is put onto the battlefield by hand");
        }
        out.effects.append(std::make_shared<PermanentCreatureEffect>(ctx.game, ctx.caster, ctx.spell));
        out.placesSpell = true;
        return {};
    }

    QString checkUndo(Server_Game *, const ResolveUndoStep &) const override
    {
        return {};
    }

    void undo(Server_Game *, const ResolveUndoStep &, GameEventStorage &) const override
    {
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makePermanentCreatureHandler()
{
    return std::make_shared<PermanentCreatureHandler>();
}

std::shared_ptr<const EffectHandler> effecthandlers::makeAnimateHandler()
{
    return std::make_shared<AnimateHandler>();
}
