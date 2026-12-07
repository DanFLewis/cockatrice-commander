// Mode$ CounterAddedOnce: one or more counters of one kind were put on a permanent on a battlefield in one go (the
// server sees each counter change as one event, so there is nothing to batch). ValidCard$ is judged against the
// permanent, CounterType$ against the kind. Counters put on players (ValidPlayer$, energy), ValidSource$ (who put them
// there), CounterAmount$ and PlayerTurn$ are not tracked and keep the trigger manual. Mode$ CounterAdded (one trigger
// per counter) is a separate mode and stays manual.

#include "../trigger_mode.h"
#include "event_params.h"

namespace rules
{

namespace
{

/// Forge counter name to the server's name (Server_Card::normalizeCounterType): lowercase, with the two P/T aliases.
QString serverCounterType(const QString &forge)
{
    const QString lower = forge.trimmed().toLower();
    if (lower == QLatin1String("p1p1")) {
        return QStringLiteral("+1/+1");
    }
    if (lower == QLatin1String("m1m1")) {
        return QStringLiteral("-1/-1");
    }
    return lower;
}

void parseCounterAddedOnce(const ScriptAbility &trigger, TriggerSpec &spec)
{
    spec.event = TriggerSpec::Event::CounterAddedOnce;
    eventparams::checkParams(trigger, spec, QStringLiteral("CounterAddedOnce"),
                             {"ValidCard", "CounterType", "Execute", "TriggerZones", "OptionalDecider"});
    const QString valid = trigger.param(QStringLiteral("ValidCard")).trimmed();
    spec.selfOnly = valid == QLatin1String("Card.Self");
    spec.validCard = eventparams::cardSelector(valid.isEmpty() ? QStringLiteral("Card") : valid, spec,
                                               QStringLiteral("ValidCard"));
    const QString type = trigger.param(QStringLiteral("CounterType")).trimmed();
    if (type.contains(QLatin1Char(',')) || type.compare(QStringLiteral("Any"), Qt::CaseInsensitive) == 0) {
        spec.unsupported.append(QStringLiteral("trigger-param:CounterAddedOnce.CounterType"));
    } else {
        spec.counterType = serverCounterType(type);
    }
}

bool counterAddedMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    if (!spec.counterType.isEmpty() && spec.counterType != context.counterType) {
        return false;
    }
    return spec.validCard.matches(context.facts) == Match::Yes;
}

} // namespace

void registerCounterAddedOnceTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("CounterAddedOnce");
    mode.apis = {QStringLiteral("CounterAddedOnce")};
    mode.parse = parseCounterAddedOnce;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::CounterAddedOnce;
    rule.matches = counterAddedMatches;
    rule.subjectIsLive = true;
    rule.defaultText = QStringLiteral("When counters are put on a permanent.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
