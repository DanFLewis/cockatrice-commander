#ifndef COCKATRICE_RULES_ANIMATE_SPEC_H
#define COCKATRICE_RULES_ANIMATE_SPEC_H

#include "card_script.h"
#include "count_expr.h"
#include "target_spec.h"
#include "valid_selector.h"

#include <QMap>
#include <QString>
#include <QStringList>

namespace rules
{

/**
 * What one `AB$/SP$/DB$ Animate` or `AnimateAll` line does, as far as the server understands it: the
 * affected permanents become something else (usually a creature with a power and toughness) for a duration.
 * Parser only; applying it is the server half, a later slice.
 *
 * `Animate` names its permanent with `Defined$` (`Self` or `Targeted`) or `ValidTgts$`; `AnimateAll` names
 * them with `ValidCards$`. Power and Toughness are integers, or an SVar name that CountExpr can evaluate.
 * No `Duration$` means until end of turn. Anything this struct has no field for (`Abilities$`,
 * `staticAbilities$`, `RemoveAllAbilities$`, other durations, other `Defined$` values, chosen types and
 * colours) is listed in `unsupported` and the line must not be run.
 */
struct AnimateSpec
{
    enum Duration
    {
        EndOfTurn,          ///< no `Duration$`, or `UntilEndOfTurn`
        Permanent,          ///< `Permanent`
        UntilHostLeavesPlay, ///< `UntilHostLeavesPlay`
        UntilYourNextTurn    ///< `UntilYourNextTurn`: lapses when the controller's next turn begins
    };

    bool present = false; ///< the line is an Animate or AnimateAll
    bool all = false;     ///< AnimateAll

    /// Animate: the animated permanent. `Defined$ Self`.
    bool defineSelf = false;
    bool defineTargeted = false; ///< `Defined$ Targeted`: the target chosen earlier in the chain
    TargetSpec targets;     ///< `ValidTgts$`
    bool hasTargets = false;
    ValidSelector validCards; ///< AnimateAll's `ValidCards$`

    bool hasPower = false;
    bool hasToughness = false;
    int power = 0;
    int toughness = 0;
    bool powerIsExpr = false; ///< power comes from powerExpr (an SVar) instead of `power`
    bool toughnessIsExpr = false;
    CountExpr powerExpr;
    CountExpr toughnessExpr;

    QStringList types;    ///< card types and supertypes added, e.g. "Artifact", "Creature"
    QStringList subTypes; ///< subtypes added, e.g. "Elemental"
    bool removeCardTypes = false;
    bool removeSubTypes = false; ///< `RemoveCreatureTypes$ True` (or `RemoveSubTypes$ True`)
    QStringList colors;          ///< "White", "Blue", "Black", "Red", "Green" or "Colorless"
    bool overwriteColors = false;
    QStringList keywords; ///< plain keywords as written, via KeywordGrant
    Duration duration = EndOfTurn;
    /// `Triggers$`: the SVars of the trigger lines the permanent gets for the duration (offered like printed ones).
    QStringList triggers;

    /// Stable reasons: `param:<key>`, `grants:<key>`, `defined:<value>`, `duration:<value>`,
    /// `types:<value>`, `colors:<value>`, `pt:<value>`, `keyword:<kw>`, `valid:<part>`, `target:<what>`,
    /// `targets:many`, `count:...` from CountExpr.
    QStringList unsupported;

    [[nodiscard]] bool isSupported() const
    {
        return present && unsupported.isEmpty();
    }

    /// @p svars is the face's SVars, for `Power$ X`. A line that is not Animate/AnimateAll gives present=false.
    static AnimateSpec parse(const ScriptAbility &ability, const QMap<QString, QString> &svars);
};

} // namespace rules

#endif
