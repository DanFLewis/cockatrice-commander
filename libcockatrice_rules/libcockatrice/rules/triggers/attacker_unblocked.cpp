// Mode$ AttackerUnblocked: an attacker was left unblocked once the blockers were confirmed; ValidDefender$ keeps it manual.
// ValidCard$ is judged against the attacker.

#include "../trigger_mode.h"
#include "blocks.h"

namespace rules
{

namespace
{

void parseAttackerUnblocked(const ScriptAbility &trigger, TriggerSpec &spec)
{
    blockparams::parseBlock(trigger, spec, TriggerSpec::Event::AttackerUnblocked, QStringLiteral("AttackerUnblocked"), false);
}

bool matchesAttackerUnblocked(const TriggerSpec &spec, const TriggerContext &context)
{
    return spec.validCard.matches(context.facts) == Match::Yes;
}

} // namespace

void registerAttackerUnblockedTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("AttackerUnblocked");
    mode.apis = {QStringLiteral("AttackerUnblocked")};
    mode.parse = parseAttackerUnblocked;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::AttackerUnblocked;
    rule.matches = matchesAttackerUnblocked;
    rule.subjectIsAttacker = true;
    rule.subjectIsLive = true;
    rule.defaultText = QStringLiteral("Whenever a creature attacks and isn't blocked.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
