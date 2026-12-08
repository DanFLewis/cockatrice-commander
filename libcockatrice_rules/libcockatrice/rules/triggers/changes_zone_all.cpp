// Mode$ ChangesZoneAll: one or more cards moved together from one zone to another. It fires once per batch, however
// many of its cards match ValidCards$. A batch is the cards of one move (a hand-made drag of several cards, one
// effect's move, one state-based action), so the server hands over one event per batch with every card in it.
// Origin$ and Destination$ are comma lists of zones ("Any" or nothing is every zone). Limits such as
// ActivationLimit$ and ResolvedLimit$ and ValidCause$ are not judged and keep the trigger manual.

#include "../trigger_mode.h"
#include "event_params.h"

namespace rules
{

namespace
{

void parseChangesZoneAll(const ScriptAbility &trigger, TriggerSpec &spec)
{
    spec.event = TriggerSpec::Event::ChangesZoneAll;
    eventparams::checkParams(trigger, spec, QStringLiteral("ChangesZoneAll"),
                             {"ValidCards", "Origin", "Destination", "Execute", "TriggerZones", "OptionalDecider", "PlayerTurn",
                              "OpponentTurn"});
    eventparams::parseTurnFilter(trigger, spec, QStringLiteral("ChangesZoneAll"));
    eventparams::parseZones(trigger.param(QStringLiteral("Origin")), QStringLiteral("Origin"), spec.originZones, spec);
    eventparams::parseZones(trigger.param(QStringLiteral("Destination")), QStringLiteral("Destination"),
                            spec.destinationZones, spec);
    spec.validCard = eventparams::cardSelector(trigger.param(QStringLiteral("ValidCards")), spec,
                                               QStringLiteral("ValidCards"));
}

/// Fires when the batch went the way the trigger names and at least one of its cards is a clear match.
bool batchMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    if ((spec.turn == TriggerSpec::TurnFilter::YourTurn && !context.controllerIsTurnPlayer) ||
        (spec.turn == TriggerSpec::TurnFilter::OpponentTurn && context.controllerIsTurnPlayer)) {
        return false;
    }
    if ((!spec.originZones.isEmpty() && !spec.originZones.contains(context.originZone)) ||
        (!spec.destinationZones.isEmpty() && !spec.destinationZones.contains(context.destinationZone))) {
        return false;
    }
    for (const CardFacts &facts : context.batch) {
        if (spec.validCard.matches(facts) == Match::Yes) {
            return true;
        }
    }
    return false;
}

} // namespace

void registerChangesZoneAllTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("ChangesZoneAll");
    mode.apis = {QStringLiteral("ChangesZoneAll")};
    mode.parse = parseChangesZoneAll;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::ChangesZoneAll;
    rule.matches = batchMatches;
    rule.subjectIsBatch = true;
    rule.watchesLeavers = true;
    rule.defaultText = QStringLiteral("When one or more cards change zones.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
