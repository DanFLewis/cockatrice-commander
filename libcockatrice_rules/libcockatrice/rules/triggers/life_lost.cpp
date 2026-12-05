// Mode$ LifeLost: a player's life total went down. Optional PlayerTurn$ / OpponentTurn$ checks whose turn it is;
// conditions on the amount, cause or limits keep the trigger manual.

#include "../trigger_mode.h"
#include "event_params.h"

namespace rules
{

namespace
{

void parseLifeLost(const ScriptAbility &trigger, TriggerSpec &spec)
{
    spec.event = TriggerSpec::Event::LifeLost;
    eventparams::checkParams(trigger, spec, QStringLiteral("LifeLost"),
                             {"ValidPlayer", "Execute", "TriggerZones", "OptionalDecider", "PlayerTurn",
                              "OpponentTurn"});
    if (!trigger.has(QStringLiteral("ValidPlayer")) ||
        !eventparams::playerFilter(trigger.param(QStringLiteral("ValidPlayer")), spec.player)) {
        spec.unsupported.append(QStringLiteral("trigger-param:LifeLost.ValidPlayer"));
    }
    eventparams::parseTurnFilter(trigger, spec, QStringLiteral("LifeLost"));
}

bool lifeLostMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    if ((spec.turn == TriggerSpec::TurnFilter::YourTurn && !context.controllerIsTurnPlayer) ||
        (spec.turn == TriggerSpec::TurnFilter::OpponentTurn && context.controllerIsTurnPlayer)) {
        return false;
    }
    return spec.player == TriggerSpec::PlayerFilter::Any ||
           (spec.player == TriggerSpec::PlayerFilter::You) == context.subjectIsController;
}

} // namespace

void registerLifeLostTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("LifeLost");
    mode.apis = {QStringLiteral("LifeLost")};
    mode.parse = parseLifeLost;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::LifeLost;
    rule.matches = lifeLostMatches;
    rule.subjectIsPlayer = true;
    rule.defaultText = QStringLiteral("When a player loses life.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
