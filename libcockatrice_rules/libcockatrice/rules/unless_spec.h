#ifndef COCKATRICE_RULES_UNLESS_SPEC_H
#define COCKATRICE_RULES_UNLESS_SPEC_H

#include "card_script.h"
#include "cost.h"
#include "count_expr.h"

#include <QMap>
#include <QString>
#include <QStringList>

namespace rules
{

/**
 * `UnlessCost$` on an effect link (PROMPT-S6): a player may pay a cost, and the effect happens only if they decline
 * (or, with `UnlessSwitched$ True`, only if they pay). The server asks the payer through an UNLESS_PAY prompt and
 * pays from their mana pool. Parsing only. Generic over every effect API: the link is checked and resolved without
 * the Unless parameters (see stripped()), so the effect's own handler never sees them.
 */
struct UnlessSpec
{
    enum class Payer
    {
        You,       ///< the caster (UnlessPayer$ You, or none given)
        Triggering, ///< the player the trigger event is about (TriggeredCardController, TriggeredPlayer)
        Targeted    ///< the controller of the link's own target (UnlessPayer$ TargetedController; Counter's default)
    };

    bool present = false;        ///< the link has UnlessCost$
    Cost cost;                   ///< the mana cost offered (a literal cost; empty when variable)
    /// UNLESS-VARIABLE-MANA: `UnlessCost$ X` / `Y` with an SVar CountExpr reads. The generic mana amount is worked out
    /// from amountText when the unless is planned; cost stays empty.
    bool variable = false;
    QString amountText;
    Payer payer = Payer::You;
    bool activator = false;      ///< UnlessPayer$ TriggeredActivator: only a SpellCast trigger knows the caster
    bool switched = false;       ///< UnlessSwitched$ True: the effect happens only when the payer pays
    /// KW-CUMULATIVE-UPKEEP: `UnlessPerCounter$ AGE`, only synthesised by the keyword expansion. The mana cost is owed
    /// once for each counter of that type on the source (including PutCounter links earlier in the same resolve).
    QString perCounter;
    QStringList unsupported;     ///< why the server does not automate it, as `unless:...` reasons

    [[nodiscard]] bool isSupported() const
    {
        return present && unsupported.isEmpty();
    }

    /// Reads the Unless parameters of @p link. A Counter link's payer defaults to the countered spell's controller
    /// (COUNTER-UNLESS), any other link's to the caster. With @p svars, a cost naming an SVar of the face (`X`) is
    /// read as a variable amount when CountExpr can evaluate it; one it can't is listed as `unless:cost:<name>:<why>`.
    static UnlessSpec parse(const ScriptAbility &link, const QMap<QString, QString> *svars = nullptr);

    /// @p link without UnlessCost$, UnlessPayer$ and UnlessSwitched$.
    static ScriptAbility stripped(const ScriptAbility &link);
};

} // namespace rules

#endif
