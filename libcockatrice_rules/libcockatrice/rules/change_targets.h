#ifndef COCKATRICE_RULES_CHANGE_TARGETS_H
#define COCKATRICE_RULES_CHANGE_TARGETS_H

#include "card_script.h"
#include "valid_selector.h"

#include <QMap>
#include <QString>
#include <QStringList>

namespace rules
{

/**
 * What a Forge `ChangeTargets` link asks for (CHANGE-TARGETS): "change the target of target spell with a single target",
 * "you may choose new targets for target spell". Parsing only. The stack object is named by one target (`ValidTgts$` with
 * `TargetType$`) or by `Defined$ TriggeredSpellAbility`. Everything outside the captured set (DefinedMagnet$,
 * ChangeSingleTarget$, RandomTarget$, Chooser$, UnlessCost$, TargetRestriction$, TargetValidTargeting$, Defined$ Targeted,
 * numTargets / IsTargeting filters, ...) adds a reason to `unsupported` and the link stays manual.
 */
struct ChangeTargetsSpec
{
    QString kind;      ///< `SP`, `AB` or `DB`
    QString defined;   ///< `Defined$` as written
    QString validTgts; ///< `ValidTgts$` as written, empty when the link does not target
    ValidSelector tgts;
    QString targetType;         ///< `TargetType$` as written (empty: a spell)
    bool optional = false;      ///< `Optional$ True`: "you may choose new targets"
    bool singleTarget = false;  ///< every `TargetType$` alternative says `.singleTarget`: only a spell with one target is legal
    QStringList unsupported;    ///< short reasons, deduplicated, in the order met

    [[nodiscard]] bool isSupported() const
    {
        return unsupported.isEmpty();
    }

    /// Parses one ability line; false when its API is not ChangeTargets (the spec is then untouched).
    static bool parse(const ScriptAbility &line, ChangeTargetsSpec &out);

    /// The stack-object kinds `targetType` allows for @p kind (`Spell`, `Activated`, `Triggered`), whose controller is
    /// @p youControl (the link's controller). `SpellAbility` stands for all three, `.YouCtrl` limits to the link's controller.
    [[nodiscard]] bool allowsKind(const QString &kind, bool youControl) const;
};

} // namespace rules

#endif
