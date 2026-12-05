// Mode$ Attacks / AttackersDeclared: parsed only (trigger_attacks.h); the trigger stays manual behind `trigger:<Mode>`.

#include "../trigger_mode.h"

namespace rules
{

namespace
{

void parseAttacks(const ScriptAbility &trigger, TriggerSpec &spec)
{
    // Gate stays until the server slice that notes attackers and offers these triggers removes it.
    spec.unsupported.append(QStringLiteral("trigger:") + trigger.api);
    spec.event = TriggerSpec::Event::Attacks;
    spec.attacks = AttacksSpec::parse(trigger);
    spec.selfOnly = spec.attacks.selfOnly;
    spec.validCard = spec.attacks.attackers;
    spec.unsupported.append(spec.attacks.unsupported);
}

} // namespace

void registerAttacksTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("Attacks");
    mode.apis = {QStringLiteral("Attacks"), QStringLiteral("AttackersDeclared")};
    mode.parse = parseAttacks;
    registry.add(mode);
}

} // namespace rules
