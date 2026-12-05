#ifndef COCKATRICE_RULES_CHOOSE_SPEC_H
#define COCKATRICE_RULES_CHOOSE_SPEC_H

#include "card_script.h"

#include <QStringList>

namespace rules
{

/**
 * `ChooseType` / `ChooseColor`: what the player may choose between. Only a closed list can go through the prompt
 * protocol, so a `Type$ Creature` choice is offered from the card scripts (CardScriptLibrary::creatureTypes), `Type$ Card` from the card types and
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

    /// @p creatureTypes is the library's CardScriptLibrary::creatureTypes(), read from the Forge cardsfolder; a
    /// `Type$ Creature` choice with an empty list can't be offered and reports `choose:creature-types-unavailable`.
    /// Null (the support check, which can't see the library) assumes the list exists.
    static ChooseSpec parse(const ScriptAbility &link, const QStringList *creatureTypes = nullptr);
};

} // namespace rules

#endif
