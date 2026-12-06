#include "trigger_spec.h"

#include "trigger_mode.h"

namespace rules
{

namespace
{

/// The intervening-if parameters every trigger mode shares (CR 603.4). They are read once, here, by the evaluator the
/// Continuous statics use, so a mode's own known-key list needs no entry for them.
const QStringList &gateKeys()
{
    static const QStringList keys = {"CheckSVar",     "SVarCompare",   "IsPresent",        "PresentCompare",
                                     "PresentZone",   "Condition",     "IsPresent2",       "PresentCompare2",
                                     "PresentZone2",  "PresentPlayer", "PresentDefined",   "CheckSecondSVar",
                                     "SecondSVarCompare", "CheckThirdSVar", "ThirdSVarCompare", "IsPresent3",
                                     "PresentCompare3", "PresentZone3"};
    return keys;
}

void parseGate(const ScriptAbility &trigger, TriggerSpec &spec)
{
    ScriptAbility copy;
    copy.kind = QStringLiteral("Mode");
    copy.api = QStringLiteral("Continuous");
    QStringList present;
    for (const auto &param : trigger.params) {
        if (gateKeys().contains(param.first)) {
            copy.params.append(param);
            present.append(param.first);
        }
    }
    if (present.isEmpty()) {
        return;
    }
    spec.gate = StaticCondition::parseParams(copy);
    const QString prefix = QStringLiteral("trigger-param:");
    if (spec.gate.isSupported()) {
        // The mode listed these as unknown; the gate now judges them.
        for (const QString &key : present) {
            const QString suffix = QLatin1Char('.') + key;
            for (int i = spec.unsupported.size() - 1; i >= 0; --i) {
                if (spec.unsupported[i].startsWith(prefix) && spec.unsupported[i].endsWith(suffix)) {
                    spec.unsupported.removeAt(i);
                }
            }
        }
        return;
    }
    // Unsupported condition: the trigger stays manual, naming each parameter.
    for (const QString &key : present) {
        const QString reason = prefix + spec.mode + QLatin1Char('.') + key;
        if (!spec.unsupported.contains(reason)) {
            spec.unsupported.append(reason);
        }
    }
    spec.phaseReady = false;
}

} // namespace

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
        parseGate(trigger, spec);
    } else {
        spec.unsupported.append(QStringLiteral("trigger:") + trigger.api);
    }
    return spec;
}

} // namespace rules
