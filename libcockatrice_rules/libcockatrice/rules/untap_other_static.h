#ifndef COCKATRICE_RULES_UNTAP_OTHER_STATIC_H
#define COCKATRICE_RULES_UNTAP_OTHER_STATIC_H

#include "card_script.h"
#include "valid_selector.h"

#include <QStringList>

namespace rules
{

/**
 * `S:Mode$ UntapOtherPlayer | ValidCard$ <selector> [| ValidPlayer$ Opponent]`: "untap <those permanents> during each
 * other player's untap step". The selector is judged from the source controller's side (`YouCtrl`). Without
 * `ValidPlayer$` it runs in every other player's untap step; `ValidPlayer$ Opponent` only in an opponent's.
 *
 * A gate (`IsPresent$`), a source in the command zone, or a selector the server can't read keeps the line unsupported.
 */
struct UntapOtherStatic
{
    bool present = false; ///< a Mode$ UntapOtherPlayer line
    ValidSelector valid;
    bool opponentOnly = false;
    QStringList reasons; ///< stable reasons (`param:...`, `valid:...`, `zone:...`)

    [[nodiscard]] bool isSupported() const
    {
        return present && reasons.isEmpty();
    }

    static UntapOtherStatic parse(const ScriptAbility &ability);
};

} // namespace rules

#endif
