// Mode$ RingTemptsYou: the Ring tempted a player (CR 701.54) and they chose a creature as their Ring-bearer. The event's
// subject is the chosen bearer. ValidCard$ is judged against the bearer; ValidPlayer$ (the tempted player) is judged
// through the bearer's controller, which is the tempted player. When the player controls no creature the Ring still
// tempts them, but no bearer is chosen and the server offers no trigger for it (that stays manual).

#include "../trigger_mode.h"
#include "event_params.h"

namespace rules
{

namespace
{

void parseRingTempts(const ScriptAbility &trigger, TriggerSpec &spec)
{
    spec.event = TriggerSpec::Event::RingTempts;
    eventparams::checkParams(trigger, spec, QStringLiteral("RingTemptsYou"),
                             {"ValidCard", "ValidPlayer", "Execute", "TriggerZones", "OptionalDecider"});
    const QString valid = trigger.param(QStringLiteral("ValidCard")).trimmed();
    spec.validCard = eventparams::cardSelector(valid.isEmpty() ? QStringLiteral("Card") : valid, spec,
                                               QStringLiteral("ValidCard"));
    if (trigger.has(QStringLiteral("ValidPlayer")) &&
        !eventparams::playerFilter(trigger.param(QStringLiteral("ValidPlayer")), spec.player)) {
        spec.unsupported.append(QStringLiteral("trigger-param:RingTemptsYou.ValidPlayer"));
    }
}

bool ringTemptsMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    if (spec.player == TriggerSpec::PlayerFilter::You && !context.facts.youControl) {
        return false;
    }
    if (spec.player == TriggerSpec::PlayerFilter::Opponent && context.facts.youControl) {
        return false;
    }
    return spec.validCard.matches(context.facts) == Match::Yes;
}

} // namespace

void registerRingTemptsTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("RingTemptsYou");
    mode.apis = {QStringLiteral("RingTemptsYou")};
    mode.parse = parseRingTempts;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::RingTempts;
    rule.matches = ringTemptsMatches;
    rule.subjectIsLive = true;
    rule.defaultText = QStringLiteral("Whenever the Ring tempts you.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
