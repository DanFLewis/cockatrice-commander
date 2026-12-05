#ifndef COCKATRICE_RULES_DEFINED_SPEC_H
#define COCKATRICE_RULES_DEFINED_SPEC_H

#include "valid_selector.h"

#include <QString>
#include <QStringList>

namespace rules
{

/**
 * The card-valued `Defined$` forms an untargeted effect names its subject with (DEFINED-S1). One parser the
 * card effects share (Pump, Destroy, ChangeZone); the server side reads the same spec in
 * game/defined_resolver.h.
 *
 *  - `Self`: the effect's own permanent (an activated ability's or trigger's source).
 *  - `Targeted`, `ParentTarget`: the one target of the chain's targeted link.
 *  - `Enchanted`, `Equipped`: the permanent the source is attached to.
 *  - `Remembered`: the cards an earlier link of the same resolve remembered.
 *  - `Valid <selector>`: every battlefield permanent matching the selector (only where the caller allows it).
 *
 * Anything else (`TriggeredCard...`, `ChosenCard`, `Imprinted`, `You`...) is unsupported, and the reason names the
 * form, so the ability stays manual.
 */
struct DefinedSpec
{
    enum Kind
    {
        Unsupported,
        Self,
        Targeted,
        Enchanted,
        Equipped,
        Remembered,
        ValidCards
    };

    Kind kind = Unsupported;
    QString form;               ///< the value as written
    ValidSelector selector;     ///< for ValidCards
    QStringList selectorErrors; ///< what ValidSelector could not read, for ValidCards

    static DefinedSpec parse(const QString &value);

    /// Whether the server can read the form (a ValidCards selector must be fully understood).
    [[nodiscard]] bool isSupported() const
    {
        return kind != Unsupported && (kind != ValidCards || selectorErrors.isEmpty());
    }
    /// Reads the chain's one target, so an earlier link must have drawn an arrow.
    [[nodiscard]] bool needsTarget() const
    {
        return kind == Targeted;
    }
    /// Reads cards an earlier link of the same resolve remembered.
    [[nodiscard]] bool needsRemembered() const
    {
        return kind == Remembered;
    }
    /// The refusal reasons for @p api: empty when supported, else `defined:<api>.<form>` or the selector's `valid:` parts.
    /// @p allowValid says whether `Valid <selector>` is a form this API reads.
    [[nodiscard]] QStringList reasons(const QString &api, bool allowValid) const;
};

} // namespace rules

#endif
