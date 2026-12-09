// Mode$ AbilityCast: a player activated an ability. Only exhaust abilities (`ValidSA$ Activated.Exhaust`) are noted,
// both the ones put on a stack and exhaust mana abilities. ValidActivatingPlayer$ is who activated it. Every other
// ValidSA$ (including `+!ManaAbility`, which would need the activation's kind) keeps the trigger manual.

#include "../trigger_mode.h"
#include "event_params.h"

namespace rules
{

namespace
{

void parseAbilityCast(const ScriptAbility &trigger, TriggerSpec &spec)
{
    spec.event = TriggerSpec::Event::ExhaustActivated;
    eventparams::checkParams(trigger, spec, QStringLiteral("AbilityCast"),
                             {"ValidActivatingPlayer", "ValidSA", "Execute", "TriggerZones", "OptionalDecider"});
    if (eventparams::watchZonesSupported(trigger.param(QStringLiteral("TriggerZones")))) {
        // The event is about a player, so a graveyard or command zone watcher judges it like a permanent.
        spec.unsupported.removeAll(QStringLiteral("trigger-param:AbilityCast.TriggerZones"));
    }
    if (!eventparams::playerFilter(trigger.param(QStringLiteral("ValidActivatingPlayer")), spec.player)) {
        spec.unsupported.append(QStringLiteral("trigger-param:AbilityCast.ValidActivatingPlayer"));
    }
    if (trigger.param(QStringLiteral("ValidSA")).trimmed() != QLatin1String("Activated.Exhaust")) {
        spec.unsupported.append(QStringLiteral("trigger-param:AbilityCast.ValidSA"));
    }
}

bool abilityCastMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    return spec.player == TriggerSpec::PlayerFilter::Any ||
           (spec.player == TriggerSpec::PlayerFilter::You) == context.subjectIsController;
}

} // namespace

void registerAbilityCastTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("AbilityCast");
    mode.apis = {QStringLiteral("AbilityCast")};
    mode.parse = parseAbilityCast;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::ExhaustActivated;
    rule.matches = abilityCastMatches;
    rule.subjectIsPlayer = true;
    rule.defaultText = QStringLiteral("When an exhaust ability is activated.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
