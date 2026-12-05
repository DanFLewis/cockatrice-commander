// Mode$ SpellCast: parsed only (trigger_spellcast.h); the trigger stays manual behind `trigger:SpellCast`.

#include "../trigger_mode.h"
#include "../trigger_spellcast.h"

namespace rules
{

void registerSpellCastTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("SpellCast");
    mode.apis = {QStringLiteral("SpellCast")};
    mode.parse = parseSpellCast;
    registry.add(mode);
}

} // namespace rules
