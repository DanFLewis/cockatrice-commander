#ifndef COCKATRICE_RULES_TRIGGER_SPEC_H
#define COCKATRICE_RULES_TRIGGER_SPEC_H

#include "card_script.h"
#include "trigger_attacks.h"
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
        Phase,   ///< a turn phase began; parsed only, the trigger stays manual (see phaseReady)
        Attacks, ///< a creature was declared as an attacker; parsed only, stays manual (see attacks)
    };
    enum class PlayerFilter
    {
        Any,
        You,
        Opponent
    };

    Event event = Event::None;
    int phase = -1; ///< Phase triggers: Cockatrice phase number (Upkeep 1, Draw 2, Main1 3, BeginCombat 4, EndCombat 8, Main2 9, End 10)
    PlayerFilter player = PlayerFilter::Any; ///< Phase triggers: `ValidPlayer$`, whose phase it is
    /// Phase triggers: the only thing keeping it manual is the `trigger:Phase` gate itself. Never makes
    /// supported() or matches() true.
    bool phaseReady = false;
    bool selfOnly = false; ///< `ValidCard$ Card.Self` exactly: only the card itself can set it off
    ValidSelector validCard; ///< `ValidCard$`, judged against the card that entered or died
    QString mode;          ///< the Mode$ value, or "(unparsed)"
    QStringList unsupported;
    /// Attacks / AttackersDeclared triggers: the parsed shape. Its own `unsupported` reasons are folded into
    /// `unsupported` next to the `trigger:<Mode>` gate, which keeps the trigger manual.
    AttacksSpec attacks;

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
