// Mode$ TurnFaceUp: a face-down permanent on a battlefield was turned face up (the flip command). ValidCard$ is
// judged against the permanent as it is face up. The trigger fires on any flip that turns the permanent face up. A
// flip sent with pay_cost pays the card's turn-face-up cost first (server_morph.cpp); a plain flip pays nothing, so
// whether turning it up was legal stays the players' business.

#include "../trigger_mode.h"
#include "event_params.h"

namespace rules
{

namespace
{

void parseTurnFaceUp(const ScriptAbility &trigger, TriggerSpec &spec)
{
    spec.event = TriggerSpec::Event::TurnFaceUp;
    eventparams::checkParams(trigger, spec, QStringLiteral("TurnFaceUp"),
                             {"ValidCard", "Execute", "TriggerZones", "OptionalDecider"});
    const QString valid = trigger.param(QStringLiteral("ValidCard")).trimmed();
    spec.selfOnly = valid == QLatin1String("Card.Self");
    spec.validCard = eventparams::cardSelector(valid.isEmpty() ? QStringLiteral("Card") : valid, spec,
                                               QStringLiteral("ValidCard"));
}

bool turnFaceUpMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    return spec.validCard.matches(context.facts) == Match::Yes;
}

} // namespace

void registerTurnFaceUpTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("TurnFaceUp");
    mode.apis = {QStringLiteral("TurnFaceUp")};
    mode.parse = parseTurnFaceUp;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::TurnFaceUp;
    rule.matches = turnFaceUpMatches;
    rule.subjectIsLive = true;
    rule.defaultText = QStringLiteral("When a permanent is turned face up.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
