#ifndef COCKATRICE_RULES_EFFECTS_EFFECT_STATIC_H
#define COCKATRICE_RULES_EFFECTS_EFFECT_STATIC_H

#include "../card_script.h"

#include <QMap>
#include <QString>
#include <QStringList>

namespace rules
{

/// What an `Effect` link adds, as far as the server can run it: one static ability held until end of turn.
struct EffectStaticSpec
{
    QString svar;          ///< the SVar `StaticAbilities$` names
    ScriptAbility ability; ///< that SVar's static line, parsed
    QStringList reasons;   ///< why the link can't be run; empty when it can

    [[nodiscard]] bool supported() const
    {
        return reasons.isEmpty() && !svar.isEmpty();
    }

    /// Reads @p link (`DB$ Effect | StaticAbilities$ Name`) against the face's @p svars. Supported: no `Duration$` or an
    /// end-of-turn one, one named static that a P/T, keyword or combat-restriction compute can evaluate, and no
    /// triggers, replacements or remembered cards. Reasons are stable keys (`param:Effect.Triggers`, `static:...`).
    static EffectStaticSpec parse(const ScriptAbility &link, const QMap<QString, QString> &svars);
};

} // namespace rules

#endif
