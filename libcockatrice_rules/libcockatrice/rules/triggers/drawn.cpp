// Mode$ Drawn: a player drew a card. The card is never named (it is hidden), so ValidCard$ is read only for whose
// card it is; Number$ (nth draw this turn) is not tracked and keeps the trigger manual.

#include "../trigger_mode.h"
#include "event_params.h"

namespace rules
{

namespace
{

void parseDrawn(const ScriptAbility &trigger, TriggerSpec &spec)
{
    using Filter = TriggerSpec::PlayerFilter;
    spec.event = TriggerSpec::Event::Drawn;
    eventparams::checkParams(trigger, spec, QStringLiteral("Drawn"),
                             {"ValidCard", "ValidPlayer", "Execute", "TriggerZones", "OptionalDecider"});
    if (!eventparams::playerFilter(trigger.param(QStringLiteral("ValidPlayer")), spec.player)) {
        spec.unsupported.append(QStringLiteral("trigger-param:Drawn.ValidPlayer"));
    }
    // A drawn card goes to its drawer's hand, so its owner and controller are the drawer.
    const QString card = trigger.param(QStringLiteral("ValidCard")).trimmed();
    if (card.isEmpty() || card == QLatin1String("Card")) {
        spec.activator = Filter::Any;
    } else if (card == QLatin1String("Card.YouCtrl") || card == QLatin1String("Card.YouOwn")) {
        spec.activator = Filter::You;
    } else if (card == QLatin1String("Card.OppOwn") || card == QLatin1String("Card.OppCtrl")) {
        spec.activator = Filter::Opponent;
    } else {
        spec.unsupported.append(QStringLiteral("trigger-valid:ValidCard.") + card);
    }
}

bool filterAccepts(TriggerSpec::PlayerFilter filter, bool isController)
{
    return filter == TriggerSpec::PlayerFilter::Any ||
           (filter == TriggerSpec::PlayerFilter::You) == isController;
}

bool drawnMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    return filterAccepts(spec.player, context.subjectIsController) &&
           filterAccepts(spec.activator, context.subjectIsController);
}

} // namespace

void registerDrawnTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("Drawn");
    mode.apis = {QStringLiteral("Drawn")};
    mode.parse = parseDrawn;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::Drawn;
    rule.matches = drawnMatches;
    rule.subjectIsPlayer = true;
    rule.defaultText = QStringLiteral("When a card is drawn.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
