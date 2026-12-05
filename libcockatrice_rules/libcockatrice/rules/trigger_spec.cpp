#include "trigger_spec.h"

#include "trigger_mode.h"

namespace rules
{

TriggerSpec TriggerSpec::parse(const ScriptAbility &trigger)
{
    TriggerSpec spec;
    if (!trigger.isValid()) {
        spec.mode = QStringLiteral("(unparsed)");
        spec.unsupported.append(QStringLiteral("unparsed"));
        return spec;
    }
    spec.mode = trigger.api;
    // Each Mode$ lives in its own file under triggers/ (see TriggerModeRegistry); an unknown one stays manual.
    if (const TriggerMode *mode = TriggerModeRegistry::instance().find(trigger.api)) {
        mode->parse(trigger, spec);
    } else {
        spec.unsupported.append(QStringLiteral("trigger:") + trigger.api);
    }
    return spec;
}

} // namespace rules
