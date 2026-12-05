#ifndef COCKATRICE_RULES_PT_STATIC_H
#define COCKATRICE_RULES_PT_STATIC_H

#include "card_script.h"
#include "valid_selector.h"

namespace rules
{

/**
 * What one `S:` line does to power and toughness (docs/forge-rules.md, build order step 6).
 *
 * Additive statics (`Mode$ Continuous | Affected$ ... | AddPower$ 1 | AddToughness$ 1`) all commute in
 * layer 7c, so the server sums them. Any other static that touches P/T (setting it, amounts that are
 * not plain integers, conditions) is Unsupported: the cards it might affect stay manual. Statics that
 * do not touch P/T, or that act outside the battlefield, are None.
 */
struct PtStatic
{
    enum Kind
    {
        None,
        Additive,
        Unsupported,
    };

    Kind kind = None;
    ValidSelector affected; ///< Additive and Unsupported: the cards it applies to (every card without an Affected$)
    int power = 0;          ///< Additive: bonus to power
    int toughness = 0;      ///< Additive: bonus to toughness

    static PtStatic parse(const ScriptAbility &ability);
};

} // namespace rules

#endif
