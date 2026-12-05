// ChooseType and ChooseColor: the resolve side. The support side is libcockatrice/rules/effects/choose.cpp.
//
// The caster picks one value from a closed list (PICK_MODE; a list of one is taken without asking) and it is stored on
// the source permanent: Server_Card::chosenType / chosenColor, shown to clients as ServerInfo_Card.chosen and as a
// "Chosen:" line of the annotation, so it clears with the annotation when the card leaves the battlefield. Statics read
// the type as `ChosenType` (rules::CardFacts::sourceChosenType). Planning changes nothing; a stale answer (a value no
// longer on offer) refuses the resolve. One undo step restores the previous value and annotation.

#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"

#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/choose_spec.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("Choose");
const QString kBeforeNote = QStringLiteral("beforeNote");
const QString kAfter = QStringLiteral("after");
const QString kType = QStringLiteral("type");
const QString kColor = QStringLiteral("color");
const QString kPrefix = QStringLiteral("Chosen: ");

/// The annotation with its "Chosen:" line replaced by @p summary (removed when empty).
QString annotationWith(const QString &annotation, const QString &summary)
{
    QStringList lines;
    for (const QString &line : annotation.split(QLatin1Char('\n'))) {
        if (!line.startsWith(kPrefix)) {
            lines.append(line);
        }
    }
    QString base = lines.join(QLatin1Char('\n'));
    if (summary.isEmpty()) {
        return base;
    }
    return base.isEmpty() ? kPrefix + summary : base + QLatin1Char('\n') + kPrefix + summary;
}

/// Sets both choices and the matching annotation through the ordinary attribute event.
void store(Server_Player *player, GameEventStorage &ges, Server_Card *card, const QString &type, const QString &color)
{
    card->setChosenType(type);
    card->setChosenColor(color);
    player->setCardAttrHelper(ges, player->getPlayerId(), ZoneNames::TABLE, card->getId(), AttrAnnotation,
                              annotationWith(card->getAnnotation(), card->chosenSummary()));
}

class ChooseEffect : public PlannedEffect
{
public:
    ChooseEffect(Server_Card *_card, Server_Player *_controller, bool _isColor, QString _value)
        : card(_card), controller(_controller), isColor(_isColor), value(std::move(_value))
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &undoSteps) override
    {
        effecthandlers::applyChoice(card, controller, isColor, value, ges, undoSteps);
    }

private:
    Server_Card *card;
    Server_Player *controller;
    bool isColor;
    QString value;
};

class ChooseHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("ChooseType"), QStringLiteral("ChooseColor")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        const QStringList creatureTypes = ctx.library ? ctx.library->creatureTypes() : QStringList();
        const rules::ChooseSpec spec = rules::ChooseSpec::parse(link, &creatureTypes);
        if (!spec.reasons.isEmpty()) {
            return QStringLiteral("%1 can't be done by the server (%2); choose by hand")
                .arg(link.api, spec.reasons.join(QStringLiteral(", ")));
        }
        Server_Card *source = ctx.sourcePermanent;
        if (!source || !source->getZone() || source->getZone()->getName() != ZoneNames::TABLE ||
            !source->getZone()->getPlayer()) {
            return QStringLiteral("the permanent that makes the choice is not on the battlefield; choose by hand");
        }
        auto *controller = qobject_cast<Server_Player *>(source->getZone()->getPlayer());
        if (!controller) {
            return QStringLiteral("the permanent that makes the choice has no controller; choose by hand");
        }
        const bool isColor = spec.kind == rules::ChooseSpec::Color;
        QString value;
        if (spec.options.size() == 1) {
            value = spec.options.first();
        } else {
            PromptSpec prompt;
            prompt.kind = PromptSpec::PickMode;
            prompt.min = 1;
            prompt.max = 1;
            prompt.text = isColor ? QStringLiteral("Choose a color for %1").arg(nameOf(source))
                                  : QStringLiteral("Choose a type for %1").arg(nameOf(source));
            for (const QString &option : spec.options) {
                PromptOption o;
                o.key = option;
                o.label = option;
                prompt.options.append(o);
            }
            QStringList keys;
            if (!ctx.ask(prompt, keys)) {
                return {};
            }
            value = keys.value(0);
        }
        out.effects.append(std::make_shared<ChooseEffect>(source, controller, isColor, value));
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        Server_CardZone *table = p ? p->getZones().value(ZoneNames::TABLE) : nullptr;
        const Server_Card *card = table ? table->getCard(step.cardId) : nullptr;
        if (!card) {
            return QStringLiteral("a permanent that made a choice is no longer on the battlefield");
        }
        if (card->chosenSummary() != step.data.value(kAfter).toString()) {
            return QStringLiteral("the choice made for %1 has been changed since").arg(nameOf(card));
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &ges) const override
    {
        Server_Player *p = findLivePlayer(game, step.playerId);
        Server_Card *card = p->getZones().value(ZoneNames::TABLE)->getCard(step.cardId);
        card->setChosenType(step.data.value(kType).toString());
        card->setChosenColor(step.data.value(kColor).toString());
        p->setCardAttrHelper(ges, step.playerId, ZoneNames::TABLE, step.cardId, AttrAnnotation,
                             step.data.value(kBeforeNote).toString());
    }
};

} // namespace

void effecthandlers::applyChoice(Server_Card *card,
                                 Server_Player *controller,
                                 bool isColor,
                                 const QString &value,
                                 GameEventStorage &ges,
                                 QList<ResolveUndoStep> &undoSteps)
{
    const QString oldType = card->getChosenType();
    const QString oldColor = card->getChosenColor();
    const QString oldAnnotation = card->getAnnotation();
    store(controller, ges, card, isColor ? oldType : value, isColor ? value : oldColor);

    ResolveUndoStep step;
    step.kind = ResolveUndoStep::Handler;
    step.handler = kFamily;
    step.playerId = controller->getPlayerId();
    step.cardId = card->getId();
    step.data.insert(kType, oldType);
    step.data.insert(kColor, oldColor);
    step.data.insert(kBeforeNote, oldAnnotation);
    step.data.insert(kAfter, card->chosenSummary());
    undoSteps.append(step);
}

std::shared_ptr<const EffectHandler> effecthandlers::makeChooseHandler()
{
    return std::make_shared<ChooseHandler>();
}
