// Mode$ LifeGained: a player's life total went up. Conditions on the amount, the source or the turn keep the trigger
// manual.

#include "../trigger_mode.h"
#include "event_params.h"

namespace rules
{

namespace
{

void parseLifeGained(const ScriptAbility &trigger, TriggerSpec &spec)
{
    spec.event = TriggerSpec::Event::LifeGained;
    eventparams::checkParams(trigger, spec, QStringLiteral("LifeGained"),
                             {"ValidPlayer", "Execute", "TriggerZones", "OptionalDecider"});
    if (!trigger.has(QStringLiteral("ValidPlayer")) ||
        !eventparams::playerFilter(trigger.param(QStringLiteral("ValidPlayer")), spec.player)) {
        spec.unsupported.append(QStringLiteral("trigger-param:LifeGained.ValidPlayer"));
    }
}

bool lifeGainedMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    return spec.player == TriggerSpec::PlayerFilter::Any ||
           (spec.player == TriggerSpec::PlayerFilter::You) == context.subjectIsController;
}

} // namespace

void registerLifeGainedTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("LifeGained");
    mode.apis = {QStringLiteral("LifeGained")};
    mode.parse = parseLifeGained;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::LifeGained;
    rule.matches = lifeGainedMatches;
    rule.subjectIsPlayer = true;
    rule.defaultText = QStringLiteral("When a player gains life.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
