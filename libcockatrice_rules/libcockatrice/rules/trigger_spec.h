#ifndef COCKATRICE_RULES_TRIGGER_SPEC_H
#define COCKATRICE_RULES_TRIGGER_SPEC_H

#include "card_script.h"
#include "valid_selector.h"

#include <QStringList>

namespace rules
{

/// What a Forge `T:` line waits for, as far as the server understands it. Parsed once per line; `unsupported`
/// holds the stable reasons (`trigger:<Mode>`, `trigger-zone:...`, `trigger-valid:...`, `trigger-param:...`) that
/// keep the trigger manual. The Execute$ chain is checked separately.
struct TriggerSpec
{
    enum class Event
    {
        None,    ///< not an event the server can see
        Entered, ///< a card entered the battlefield
        Dies,    ///< a card went from the battlefield to a graveyard
    };

    Event event = Event::None;
    bool selfOnly = false; ///< `ValidCard$ Card.Self` exactly: only the card itself can set it off
    ValidSelector validCard; ///< `ValidCard$`, judged against the card that entered or died
    QString mode;          ///< the Mode$ value, or "(unparsed)"
    QStringList unsupported;

    [[nodiscard]] bool supported() const
    {
        return unsupported.isEmpty() && event != Event::None;
    }
    /// True when this trigger waits for @p what and nothing else about it keeps it manual.
    [[nodiscard]] bool matches(Event what) const
    {
        return supported() && event == what;
    }

    static TriggerSpec parse(const ScriptAbility &trigger);
};

} // namespace rules

#endif
