// Mode$ Taps: a permanent became tapped. ValidCard$ is judged against the tapped permanent; a ValidPlayer$ (who
// tapped it) is not known to the server and keeps the trigger manual.

#include "../trigger_mode.h"
#include "event_params.h"

namespace rules
{

namespace
{

void parseTaps(const ScriptAbility &trigger, TriggerSpec &spec)
{
    spec.event = TriggerSpec::Event::Taps;
    eventparams::checkParams(trigger, spec, QStringLiteral("Taps"),
                             {"ValidCard", "Execute", "TriggerZones", "OptionalDecider"});
    const QString valid = trigger.param(QStringLiteral("ValidCard")).trimmed();
    spec.selfOnly = valid == QLatin1String("Card.Self");
    spec.validCard = eventparams::cardSelector(valid, spec, QStringLiteral("ValidCard"));
}

bool tappedMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    return spec.validCard.matches(context.facts) == Match::Yes;
}

} // namespace

void registerTapsTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("Taps");
    mode.apis = {QStringLiteral("Taps")};
    mode.parse = parseTaps;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::Taps;
    rule.matches = tappedMatches;
    rule.subjectIsLive = true;
    rule.defaultText = QStringLiteral("When a permanent becomes tapped.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
