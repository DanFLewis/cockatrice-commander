#ifndef COCKATRICE_RULES_TRIGGERS_BLOCKS_H
#define COCKATRICE_RULES_TRIGGERS_BLOCKS_H

// Parsing the block trigger modes (AttackerBlocked, AttackerBlockedByCreature, AttackerUnblocked) share.

#include "event_params.h"

namespace rules
{
namespace blockparams
{

/// `ValidCard$` is the attacker, `ValidBlocker$` the blocker (@p withBlocker); either may be absent (any creature).
inline void parseBlock(const ScriptAbility &trigger,
                       TriggerSpec &spec,
                       TriggerSpec::Event event,
                       const QString &mode,
                       bool withBlocker)
{
    spec.event = event;
    QSet<QString> known = {"ValidCard", "Execute", "TriggerZones", "OptionalDecider"};
    if (withBlocker) {
        known.insert(QStringLiteral("ValidBlocker"));
    }
    eventparams::checkParams(trigger, spec, mode, known);
    QString valid = trigger.param(QStringLiteral("ValidCard")).trimmed();
    if (valid.isEmpty()) {
        valid = QStringLiteral("Card");
    }
    spec.selfOnly = valid == QLatin1String("Card.Self");
    spec.validCard = eventparams::cardSelector(valid, spec, QStringLiteral("ValidCard"));
    if (withBlocker) {
        QString blocker = trigger.param(QStringLiteral("ValidBlocker")).trimmed();
        if (blocker.isEmpty()) {
            blocker = QStringLiteral("Card");
        }
        spec.validBlocker = eventparams::cardSelector(blocker, spec, QStringLiteral("ValidBlocker"));
    }
}

} // namespace blockparams
} // namespace rules

#endif
