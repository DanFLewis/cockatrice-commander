#ifndef COCKATRICE_RULES_BLOCK_COUNT_GRANT_H
#define COCKATRICE_RULES_BLOCK_COUNT_GRANT_H

#include "card_script.h"
#include "static_condition.h"
#include "valid_selector.h"

#include <QMap>
#include <QStringList>

namespace rules
{

/**
 * What one `S:Mode$ Continuous | CanBlockAmount$ N` (or `CanBlockAny$ True`) line grants: the affected creatures
 * can block N additional creatures, or any number. Only a fixed number is supported. The selector and the gate are
 * read like KeywordGrant's; AddKeyword$ / AddPower$ / AddToughness$ on the same line belong to their own readers.
 */
struct BlockCountGrant
{
    bool present = false; ///< a Continuous static with CanBlockAmount$ or CanBlockAny$
    int extra = 0;        ///< additional creatures the affected creature can block
    bool any = false;     ///< it can block any number of creatures
    ValidSelector affected;
    StaticCondition condition;
    QStringList unsupported;

    [[nodiscard]] bool supported() const
    {
        return present && unsupported.isEmpty() && (any || extra > 0);
    }

    static BlockCountGrant parse(const ScriptAbility &ability, const QMap<QString, QString> &svars = {});
};

} // namespace rules

#endif
