#ifndef COCKATRICE_RULES_PANHARMONICON_STATIC_H
#define COCKATRICE_RULES_PANHARMONICON_STATIC_H

#include "card_script.h"
#include "valid_selector.h"

#include <QStringList>

namespace rules
{

/**
 * `S:Mode$ Panharmonicon | ValidMode$ ChangesZone[,ChangesZoneAll] | ValidCard$ <watcher> | ValidCause$ <entering card> |
 * Destination$ Battlefield`: if a card entering the battlefield causes a triggered ability of a permanent matching
 * ValidCard$ to trigger, that ability triggers an additional time. Only the "entering" form is read; every other
 * ValidMode$ (attacks, draws, dies, ...), Origin$, conditions and the no-ValidMode form stay unsupported and veto the card.
 *
 * validCard is judged against the permanent whose ability triggers, validCause against the entering card; both from the
 * point of view of the static's controller.
 */
struct PanharmoniconStatic
{
    bool isPanharmonicon = false; ///< the line is a Mode$ Panharmonicon static (supported or not)
    ValidSelector validCard;
    ValidSelector validCause;
    QStringList reasons;

    [[nodiscard]] bool isSupported() const
    {
        return isPanharmonicon && reasons.isEmpty();
    }

    static PanharmoniconStatic parse(const ScriptAbility &ability);
};

} // namespace rules

#endif
