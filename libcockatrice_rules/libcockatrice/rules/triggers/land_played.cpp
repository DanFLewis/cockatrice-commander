// Mode$ LandPlayed: a land was played (CR 305.1: a land drop, not a land put onto the battlefield by an effect).
// ValidCard$ is judged against the land on the battlefield. Origin$ names the zone it was played from. ValidSA$ (the
// permission it was played by) is not tracked and keeps the trigger manual.

#include "../trigger_mode.h"
#include "event_params.h"

namespace rules
{

namespace
{

void parseLandPlayed(const ScriptAbility &trigger, TriggerSpec &spec)
{
    spec.event = TriggerSpec::Event::LandPlayed;
    eventparams::checkParams(trigger, spec, QStringLiteral("LandPlayed"),
                             {"ValidCard", "Origin", "Execute", "TriggerZones", "OptionalDecider"});
    const QString valid = trigger.param(QStringLiteral("ValidCard")).trimmed();
    spec.selfOnly = valid == QLatin1String("Card.Self");
    spec.validCard = eventparams::cardSelector(valid.isEmpty() ? QStringLiteral("Card") : valid, spec,
                                               QStringLiteral("ValidCard"));
    eventparams::parseZones(trigger.param(QStringLiteral("Origin")), QStringLiteral("Origin"), spec.originZones, spec);
}

bool landPlayedMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    if (!spec.originZones.isEmpty() && !spec.originZones.contains(context.originZone)) {
        return false;
    }
    return spec.validCard.matches(context.facts) == Match::Yes;
}

} // namespace

void registerLandPlayedTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("LandPlayed");
    mode.apis = {QStringLiteral("LandPlayed")};
    mode.parse = parseLandPlayed;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::LandPlayed;
    rule.matches = landPlayedMatches;
    rule.subjectIsLive = true;
    rule.defaultText = QStringLiteral("When a land is played.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
