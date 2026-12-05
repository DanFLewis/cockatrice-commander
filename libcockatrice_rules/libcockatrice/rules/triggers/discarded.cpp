// Mode$ Discarded: a card was discarded from a hand. ValidCard$ is judged against the discarded card (with its owner
// known), ValidPlayer$ against whoever discarded. ValidCause$ (what made them discard) is not tracked and keeps the
// trigger manual. The server notes the event for the Discard effect and for cycling; a card a player moves from hand
// to graveyard by hand is not a discard to the server.

#include "../trigger_mode.h"
#include "event_params.h"

namespace rules
{

namespace
{

void parseDiscarded(const ScriptAbility &trigger, TriggerSpec &spec)
{
    spec.event = TriggerSpec::Event::Discarded;
    eventparams::checkParams(trigger, spec, QStringLiteral("Discarded"),
                             {"ValidCard", "ValidPlayer", "Execute", "TriggerZones", "OptionalDecider"});
    if (!eventparams::playerFilter(trigger.param(QStringLiteral("ValidPlayer")), spec.player)) {
        spec.unsupported.append(QStringLiteral("trigger-param:Discarded.ValidPlayer"));
    }
    const QString valid = trigger.param(QStringLiteral("ValidCard")).trimmed();
    spec.selfOnly = valid == QLatin1String("Card.Self");
    spec.validCard = eventparams::cardSelector(valid.isEmpty() ? QStringLiteral("Card") : valid, spec,
                                               QStringLiteral("ValidCard"));
}

bool discardedMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    if (spec.player != TriggerSpec::PlayerFilter::Any &&
        (spec.player == TriggerSpec::PlayerFilter::You) != context.facts.youControl) {
        return false; // the discarder is the card's owner, which the server records as its controller here
    }
    return spec.validCard.matches(context.facts) == Match::Yes;
}

} // namespace

void registerDiscardedTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("Discarded");
    mode.apis = {QStringLiteral("Discarded")};
    mode.parse = parseDiscarded;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::Discarded;
    rule.matches = discardedMatches;
    rule.subjectOwnedByController = true;
    rule.defaultText = QStringLiteral("When a card is discarded.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
