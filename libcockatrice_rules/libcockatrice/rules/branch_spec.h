#ifndef COCKATRICE_RULES_BRANCH_SPEC_H
#define COCKATRICE_RULES_BRANCH_SPEC_H

#include "card_script.h"

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

namespace rules
{

/**
 * `DB$ Branch` (BRANCH-SUB): `TrueSubAbility$` runs when the `BranchConditionSVar$` count passes its compare
 * (`BranchConditionSVarCompare$`, Forge's default GE1), `FalseSubAbility$` when it does not.
 *
 * The resolver plans every link before anything moves, so a Branch is rewritten into plain links that carry the
 * condition as `ConditionCheckSVar$` / `ConditionSVarCompare$` (the false side with the compare inverted). The
 * existing per-link condition gate then keeps or drops each one. The links of a sub-ability chain are flattened
 * (their own `SubAbility$` removed); the Branch's own `SubAbility$` is followed by the caller afterwards.
 */
struct BranchPlan
{
    QList<ScriptAbility> links; ///< the true side's links then the false side's, each carrying its condition
    QStringList reasons;        ///< why the Branch can't be automated; empty when it can

    static BranchPlan parse(const ScriptAbility &branch, const QMap<QString, QString> &svars);
    /// "GE1" -> "LT1", "EQ2" -> "NE2", "GTY" -> "LEY". Empty when @p compare has no known operator.
    static QString inverted(const QString &compare);
};

} // namespace rules

#endif
