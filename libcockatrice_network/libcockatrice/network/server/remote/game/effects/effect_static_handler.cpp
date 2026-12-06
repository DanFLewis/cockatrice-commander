// Effect (static abilities until end of turn): the resolve side. The support side is
// libcockatrice/rules/effects/effect_static.cpp. A resolved Effect adds one EffectStatic (ids and the SVar name,
// see server_effect_statics.h) to the game's list; the P/T, keyword and combat-restriction computes read it like a
// permanent's `S:` line, and the turn-ended hook clears it. Generic over every card: the static comes from the
// source card's script and no card name is looked at.

#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_effect_statics.h"
#include "../server_game.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/effects/effect_static.h>
#include <libcockatrice/utility/zone_names.h>

namespace
{

const QString kFamily = QStringLiteral("EffectStatic");

EffectStatic entryOf(const ResolveUndoStep &step)
{
    EffectStatic entry;
    entry.controllerId = step.playerId;
    entry.sourcePlayerId = step.data.value(QStringLiteral("sourcePlayerId")).toInt();
    entry.sourceCardId = step.cardId;
    entry.statics = step.data.value(QStringLiteral("svar")).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
    entry.replacements = step.data.value(QStringLiteral("replacements")).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
    entry.id = step.data.value(QStringLiteral("effectId")).toInt();
    entry.triggers = step.data.value(QStringLiteral("triggers")).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
    entry.permanent = step.data.value(QStringLiteral("permanent")).toBool();
    entry.untilNextTurn = step.data.value(QStringLiteral("untilNextTurn")).toBool();
    return entry; // the remembered set is not part of an entry's identity: the id is
}

class EffectStaticEffect : public PlannedEffect
{
public:
    EffectStaticEffect(Server_Game *_game, const EffectStatic &_entry) : game(_game), entry(_entry)
    {
    }

    /// FX-S4: the cards the effect remembers, each watched in the zone it is in once the earlier links have run. A card
    /// that is not in the zone ExileOnMoved / ForgetOnMoved names is not watched at all: it has already moved.
    EffectStaticEffect(Server_Game *_game, const EffectStatic &_entry, const QList<Server_Card *> &_cards, const QString &_zone)
        : game(_game), entry(_entry), cards(_cards), watchedZone(_zone)
    {
    }

    void execute(GameEventStorage &, QList<ResolveUndoStep> &undoSteps) override
    {
        for (const Server_Card *card : cards) {
            const Server_CardZone *zone = card->getZone();
            if (!zone || (!watchedZone.isEmpty() && zone->getName() != watchedZone)) {
                continue;
            }
            entry.remembered.append({card, card->getId(), zone->getName()});
        }
        entry.id = game->addEffectStatic(entry);
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        undoStep.playerId = entry.controllerId;
        undoStep.cardId = entry.sourceCardId;
        undoStep.data.insert(QStringLiteral("sourcePlayerId"), entry.sourcePlayerId);
        undoStep.data.insert(QStringLiteral("svar"), entry.statics.join(QLatin1Char(',')));
        undoStep.data.insert(QStringLiteral("replacements"), entry.replacements.join(QLatin1Char(',')));
        undoStep.data.insert(QStringLiteral("effectId"), entry.id);
        undoStep.data.insert(QStringLiteral("triggers"), entry.triggers.join(QLatin1Char(',')));
        undoStep.data.insert(QStringLiteral("permanent"), entry.permanent);
        undoStep.data.insert(QStringLiteral("untilNextTurn"), entry.untilNextTurn);
        undoSteps.append(undoStep);
    }

private:
    Server_Game *game;
    EffectStatic entry;
    QList<Server_Card *> cards;
    QString watchedZone;
};

class EffectStaticHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("Effect")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        const rules::CardFace *spellFace = ctx.spell ? serverrules::faceOf(*ctx.library, ctx.spell) : nullptr;
        const QMap<QString, QString> *svars = ctx.svars ? ctx.svars : spellFace ? &spellFace->svars : nullptr;
        if (!svars) {
            return QStringLiteral("this effect's script is not known; apply it by hand");
        }
        const rules::EffectStaticSpec spec = rules::EffectStaticSpec::parse(link, *svars);
        if (!spec.supported()) {
            return QStringLiteral("this effect's static ability is applied by hand");
        }
        // The card whose script the computes will read the static from: the spell itself, or for an offered
        // trigger the permanent it came from.
        const Server_Card *source = ctx.spell && !ctx.spell->isOfferedTrigger() ? ctx.spell : ctx.sourcePermanent;
        if (!source || !source->getZone() || !source->getZone()->getPlayer()) {
            return QStringLiteral("the source of this effect has left; apply it by hand");
        }
        const rules::CardFace *sourceFace = serverrules::faceOf(*ctx.library, source);
        if (!sourceFace) {
            return QStringLiteral("the face this effect comes from is not known; apply it by hand");
        }
        for (const QString &name : spec.triggers + spec.statics + spec.replacements) {
            if (sourceFace->svars.value(name) != svars->value(name)) {
                return QStringLiteral("the face this effect comes from is not known; apply it by hand");
            }
        }
        if (!ctx.caster) {
            return QStringLiteral("nobody controls this effect; apply it by hand");
        }
        EffectStatic entry;
        entry.controllerId = ctx.caster->getPlayerId();
        entry.sourcePlayerId = source->getZone()->getPlayer()->getPlayerId();
        entry.sourceCardId = source->getId();
        entry.statics = spec.statics;
        entry.replacements = spec.replacements;
        entry.triggers = spec.triggers;
        entry.permanent = spec.permanent;
        entry.untilNextTurn = spec.untilNextTurn;
        if (spec.rememberObjects.isEmpty()) {
            out.effects.append(std::make_shared<EffectStaticEffect>(ctx.game, entry));
            return {};
        }

        // FX-S4: which cards the effect remembers.
        QList<Server_Card *> cards;
        if (spec.rememberObjects == QLatin1String("Targeted")) {
            for (const EffectTarget &target : ctx.targets) {
                if (!target.card) {
                    return QStringLiteral("this effect remembers a player; apply it by hand");
                }
                cards.append(target.card);
            }
        } else if (spec.rememberObjects == QLatin1String("Self")) {
            Server_Card *self = ctx.sourcePermanent ? ctx.sourcePermanent : ctx.spell;
            if (!self || !self->getZone() || self->getZone()->getName() != QLatin1String(ZoneNames::TABLE)) {
                return QStringLiteral("the permanent this effect remembers has left the battlefield; apply it by hand");
            }
            cards.append(self);
        } else { // Remembered, RememberedCard: what an earlier link of this resolve remembered
            if (!ctx.remembered || !ctx.remembered->produced) {
                return QStringLiteral("this effect uses cards remembered by another effect, which the server doesn't keep; "
                                      "apply it by hand");
            }
            cards = ctx.remembered->cards;
        }
        entry.remembers = true;
        entry.exileOnMoved = !spec.exileOnMoved.isEmpty();
        entry.forgetOnMoved = !spec.forgetOnMoved.isEmpty();
        const QString moved = entry.exileOnMoved ? spec.exileOnMoved : spec.forgetOnMoved;
        QString zone;
        if (moved == QLatin1String("Battlefield")) {
            zone = ZoneNames::TABLE;
        } else if (moved == QLatin1String("Exile")) {
            zone = ZoneNames::EXILE;
        } else if (moved == QLatin1String("Graveyard")) {
            zone = ZoneNames::GRAVE;
        }
        out.effects.append(std::make_shared<EffectStaticEffect>(ctx.game, entry, cards, zone));
        return {};
    }

    QString checkUndo(Server_Game *, const ResolveUndoStep &) const override
    {
        return {}; // an effect that already ended with the turn leaves nothing to take back
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &) const override
    {
        game->removeEffectStatic(entryOf(step));
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeEffectStaticHandler()
{
    return std::make_shared<EffectStaticHandler>();
}
