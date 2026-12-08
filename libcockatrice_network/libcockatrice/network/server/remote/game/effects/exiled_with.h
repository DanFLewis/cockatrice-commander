#ifndef EXILED_WITH_H
#define EXILED_WITH_H

#include "../effect_handler.h"

#include <functional>

namespace effecthandlers
{

/// EXILED-WITH: runs @p planMove for @p link. When the link moves cards to exile and its source (the spell, or the
/// permanent whose ability this is) has a script that reads `Defined$ ExiledWith`, the effects planned by @p planMove
/// are wrapped so every card arriving in exile is recorded as exiled with that source. Shared by ChangeZone and
/// ChangeZoneAll; the records' undo steps belong to the Zone handler.
QString planRecordingExile(const rules::ScriptAbility &link,
                           const EffectPlanContext &ctx,
                           EffectPlan &out,
                           const std::function<QString()> &planMove);

} // namespace effecthandlers

#endif
