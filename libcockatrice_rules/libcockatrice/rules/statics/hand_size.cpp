#include "static_checks.h"

#include "../hand_size_static.h"

namespace rules
{
namespace statics
{

/// SetMaxHandSize$ / RaiseMaxHandSize$.
bool checkHandSize(const CardFace &, const ScriptAbility &ability, QStringList &)
{
    // Hand-size continuous statics (SetMaxHandSize$ / RaiseMaxHandSize$): applied during cleanup.
    if (HandSizeStatic::parse(ability).isSupported()) {
        return true;
    }
    return false;
}

} // namespace statics
} // namespace rules
