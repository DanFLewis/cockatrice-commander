// Mode$ AttackersDeclared: the attackers were confirmed, once per declaration however many creatures attack.
// ValidAttackers$ (any attacker passing it), AttackingPlayer$ and AttackedTarget$ are judged; the server emits one
// AttackersDeclared event per declared attacker and the mode's Once::PerWatcher keeps it to one offer. The
// ValidAttackersAmount$ keeps the trigger manual; CheckSVar$ / IsPresent$ are the shared gate in trigger_spec.cpp.

#include "../trigger_mode.h"

namespace rules
{

namespace
{

void parseAttackersDeclared(const ScriptAbility &trigger, TriggerSpec &spec)
{
    spec.event = TriggerSpec::Event::AttackersDeclared;
    spec.attacks = AttacksSpec::parse(trigger);
    spec.selfOnly = spec.attacks.selfOnly;
    spec.validCard = spec.attacks.attackers;
    spec.unsupported.append(spec.attacks.unsupported);
}

bool declaredMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    const AttacksSpec &attacks = spec.attacks;
    if (attacks.attackingPlayer == AttacksSpec::Who::You && !context.facts.youControl) {
        return false;
    }
    if (attacks.attackingPlayer == AttacksSpec::Who::Opponent && context.facts.youControl) {
        return false;
    }
    if (!attacks.attacked.any) {
        if (!context.attackedKnown) {
            return false;
        }
        const auto kind = context.attackedIsPlaneswalker ? AttackTargets::Kind::Planeswalker : AttackTargets::Kind::Player;
        if (!attacks.attacked.accepts(kind, context.attackedYours)) {
            return false;
        }
    }
    return spec.validCard.matches(context.facts) == Match::Yes;
}

} // namespace

void registerAttackersDeclaredTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("AttackersDeclared");
    mode.apis = {QStringLiteral("AttackersDeclared")};
    mode.parse = parseAttackersDeclared;
    mode.checksChain = true;

    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::AttackersDeclared;
    rule.matches = declaredMatches;
    rule.subjectIsAttacker = true;
    rule.subjectIsLive = true;
    rule.once = TriggerEventRule::Once::PerWatcher;
    rule.defaultText = QStringLiteral("Whenever creatures attack.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
