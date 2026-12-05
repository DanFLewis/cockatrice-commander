// Tap and Untap: the resolve side. The support side is libcockatrice/rules/effects/tap_untap.cpp.

#include "../defined_resolver.h"
#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/defined_spec.h>
#include <libcockatrice/rules/link_condition.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("TapUntap");

/// Taps or untaps one permanent. Undo records its state before, and is refused once it has changed again.
class TapEffect : public PlannedEffect
{
public:
    TapEffect(Server_Card *_card, Server_Player *_controller, bool _tap)
        : card(_card), controller(_controller), tap(_tap)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        if (card->getTapped() == tap) {
            return; // already as asked: nothing to change or undo
        }
        ResolveUndoStep undoStep;
        undoStep.kind = ResolveUndoStep::Handler;
        undoStep.handler = kFamily;
        undoStep.playerId = controller->getPlayerId();
        undoStep.cardId = card->getId();
        undoStep.tappedBefore = card->getTapped();
        controller->setCardAttrHelper(ges, undoStep.playerId, ZoneNames::TABLE, undoStep.cardId, AttrTapped,
                                      tap ? QStringLiteral("1") : QStringLiteral("0"));
        if (!tap && !card->getTapped() && !card->getFaceDown() && !card->isOfferedTrigger()) {
            controller->getGame()->noteCardEvent(rules::TriggerSpec::Event::Untaps, card);
        }
        undoSteps.append(undoStep);
    }

private:
    Server_Card *card;
    Server_Player *controller;
    bool tap;
};

/// RAMP-SEARCH: untaps the cards an earlier link remembered, if the link's condition holds when it runs (the cards the
/// search put onto the battlefield are counted among the lands: "if you control four or more lands, untap that land").
class UntapRememberedEffect : public PlannedEffect
{
public:
    UntapRememberedEffect(Server_Player *_controller,
                          QList<Server_Card *> _cards,
                          rules::LinkCondition _condition,
                          const rules::CardScriptLibrary *_library)
        : controller(_controller), cards(std::move(_cards)), condition(std::move(_condition)), library(_library)
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        Server_CardZone *table = controller->getZones().value(ZoneNames::TABLE);
        if (!table) {
            return;
        }
        if (condition.present) {
            int count = 0;
            const QList<Server_Card *> &counted = condition.onRemembered ? cards : table->getCards();
            for (const Server_Card *card : counted) {
                rules::CardFacts facts = serverrules::factsOf(*library, card, true, false);
                facts.rememberedKnown = true;
                facts.isRemembered = cards.contains(const_cast<Server_Card *>(card));
                if (condition.selector.matches(facts) == rules::Match::Yes) {
                    ++count;
                }
            }
            if (!condition.compare.test(count, condition.compare.value)) {
                return;
            }
        }
        for (Server_Card *card : cards) {
            if (table->getCard(card->getId()) == card) {
                TapEffect(card, controller, false).execute(ges, undoSteps);
            }
        }
    }

private:
    Server_Player *controller;
    QList<Server_Card *> cards;
    rules::LinkCondition condition;
    const rules::CardScriptLibrary *library;
};

class TapUntapHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("Tap"), QStringLiteral("Untap")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        if (!ctx.targeted && link.api == QLatin1String("Untap") &&
            link.param(QStringLiteral("Defined")).trimmed() == QLatin1String("Remembered")) {
            const rules::LinkCondition condition = rules::LinkCondition::parse(link);
            if (!ctx.remembered || !ctx.remembered->produced || !ctx.caster || !ctx.library || !condition.isSupported()) {
                return QStringLiteral("Untap is not resolved by the server yet");
            }
            out.effects.append(
                std::make_shared<UntapRememberedEffect>(ctx.caster, ctx.remembered->cards, condition, ctx.library));
            return {};
        }
        const bool tap = link.api == QLatin1String("Tap");
        if (!link.has(QStringLiteral("ValidTgts"))) {
            // TAP-DEFINED: Defined$ names the permanents; a missing Defined$ is Self (Forge's default).
            const QString defined = link.param(QStringLiteral("Defined")).trimmed();
            QList<EffectTarget> subjects;
            if (const QString reason = definedresolver::resolveCards(
                    rules::DefinedSpec::parse(defined.isEmpty() ? QStringLiteral("Self") : defined), ctx,
                    ZoneNames::TABLE, subjects);
                !reason.isEmpty()) {
                return reason;
            }
            for (const EffectTarget &each : subjects) {
                out.effects.append(std::make_shared<TapEffect>(each.card, each.controller, tap));
            }
            return {};
        }
        if (!ctx.targeted) {
            return QStringLiteral("%1 is not resolved by the server yet").arg(link.api);
        }
        if (!ctx.targetCard) {
            return QStringLiteral("this spell targets a card, not a player");
        }
        if (ctx.targets.isEmpty()) {
            out.effects.append(std::make_shared<TapEffect>(ctx.targetCard, ctx.targetController, tap));
            return {};
        }
        for (const EffectTarget &each : ctx.targets) {
            if (!each.card) {
                return QStringLiteral("this spell targets a card, not a player");
            }
            out.effects.append(std::make_shared<TapEffect>(each.card, each.controller, tap));
        }
        return {};
    }

    bool multipleTargets() const override
    {
        return true;
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
        const Server_Card *permanent = table ? table->getCard(step.cardId) : nullptr;
        if (!permanent) {
            return QStringLiteral("a tapped or untapped permanent is no longer on the battlefield");
        }
        if (permanent->getTapped() == step.tappedBefore) {
            return QStringLiteral("%1 has been tapped or untapped since the resolve").arg(nameOf(permanent));
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        p->setCardAttrHelper(ges, step.playerId, ZoneNames::TABLE, step.cardId, AttrTapped,
                             step.tappedBefore ? QStringLiteral("1") : QStringLiteral("0"));
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeTapUntapHandler()
{
    return std::make_shared<TapUntapHandler>();
}
