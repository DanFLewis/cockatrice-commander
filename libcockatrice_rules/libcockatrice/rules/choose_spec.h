#ifndef COCKATRICE_RULES_CHOOSE_SPEC_H
#define COCKATRICE_RULES_CHOOSE_SPEC_H

#include "card_script.h"

#include <QStringList>

namespace rules
{

/**
 * `ChooseType` / `ChooseColor`: what the player may choose between. Only a closed list can go through the prompt
 * protocol, so a `Type$ Creature` choice is offered from kCreatureTypes, `Type$ Card` from the card types and
 * `Type$ Basic Land` from the basic land types, each narrowed by `ValidTypes$` / `InvalidTypes$`; a colour choice
 * from the five colours minus `Exclude$`. Anything else (`AtRandom$`, `Secretly$`, a type read from a zone, free
 * text such as `Type$ Letter`) leaves @ref reasons filled and stays manual. Parameter names are not checked here:
 * the registered check does that with checkLinkParams().
 */
struct ChooseSpec
{
    enum Kind
    {
        Type,
        Color
    };
    Kind kind = Type;
    QStringList options; ///< the values on offer, in display order
    QStringList reasons; ///< why the choice can't be automated (`choose:<why>`); empty when it can

    static ChooseSpec parse(const ScriptAbility &link);
    /// The creature types the server offers (comparison is case-sensitive: the card type line's spelling).
    static const QStringList &creatureTypes();
};

} // namespace rules

#endif
