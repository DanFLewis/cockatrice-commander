// TargetOnly: the resolve side. The support side is libcockatrice/rules/effects/target_only.cpp.
//
// The link changes nothing. Its targets are read, and rechecked for legality, by the resolver like any targeted link's
// (TGT-LINKS), and stay in the plan context for the links after it (`Defined$ Targeted` / `ParentTarget`), so the
// whole chain is one resolve and one undo.

#include "../effect_handler.h"
#include "../server_card.h"

#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/utility/zone_names.h>

namespace
{

const QString kFamily = QStringLiteral("TargetOnly");

class TargetOnlyHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("TargetOnly")};
    }

    /// TGTZONE: `TgtZone$ Graveyard` picks the target in any player's graveyard instead of on a battlefield.
    QStringList targetZonesFor(const rules::ScriptAbility &link) const override
    {
        if (link.param(QStringLiteral("TgtZone")).trimmed() == QLatin1String("Graveyard")) {
            return {QString::fromLatin1(ZoneNames::GRAVE)};
        }
        return targetZones();
    }

    bool multipleTargets() const override
    {
        return true;
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        if (!ctx.targeted) {
            return QStringLiteral("TargetOnly needs targets; resolve it by hand");
        }
        out.counts = false; // it only chooses: a resolve with nothing else supported is still "not automated"
        // `RememberObjects$` remembers this link's own card targets when it names `Targeted` or `ThisTargetedCard`.
        const QString objects = link.param(QStringLiteral("RememberObjects")).trimmed();
        const bool remember = link.param(QStringLiteral("RememberTargets")).trimmed() == QLatin1String("True") ||
                              objects == QLatin1String("Targeted") || objects == QLatin1String("ThisTargetedCard");
        if (remember && ctx.remembered) {
            for (const EffectTarget &each : ctx.targets) {
                if (each.card && !ctx.remembered->cards.contains(each.card)) {
                    ctx.remembered->cards.append(each.card);
                }
            }
            ctx.remembered->produced = true;
        }
        return {};
    }

    QString checkUndo(Server_Game *, const ResolveUndoStep &) const override
    {
        return {}; // never records a step
    }

    void undo(Server_Game *, const ResolveUndoStep &, GameEventStorage &) const override
    {
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeTargetOnlyHandler()
{
    return std::make_shared<TargetOnlyHandler>();
}
