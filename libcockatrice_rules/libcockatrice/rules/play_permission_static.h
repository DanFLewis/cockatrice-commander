#ifndef COCKATRICE_RULES_PLAY_PERMISSION_STATIC_H
#define COCKATRICE_RULES_PLAY_PERMISSION_STATIC_H

#include "card_script.h"
#include "valid_selector.h"

#include <QString>
#include <QStringList>

namespace rules
{

/**
 * A static that lets its controller play cards from a zone other than the hand:
 * `S:Mode$ Continuous | Affected$ <selector> | AffectedZone$ Graveyard|Exile|Library | MayPlay$ True`.
 *
 * Only the plain permission is read. Lines that also change the price (`RaiseCost$`, `MayPlayWithoutManaCost$`,
 * `MayPlayAltManaCost$`), limit the use (`MayPlayLimit$`, `ValidSA$`), grant a look (`MayLookAt$`) or carry a
 * condition keep a specific reason and stay manual. Lines without `MayPlay$` are not this static (kind None).
 *
 * `TopLibrary` in the selector is read out of it: it sets `topOnly` and the selector is left with the rest.
 * "You" in the selector means the host's controller; for a card in a graveyard or exile the server judges
 * `YouCtrl` and `YouOwn` by its owner.
 */
struct PlayPermissionStatic
{
    bool present = false;
    QString zone;       ///< AffectedZone$: Graveyard, Exile or Library
    QString effectZone; ///< where the host must be for the static to apply: Battlefield (default), Graveyard, Exile, All
    bool topOnly = false;
    ValidSelector affected;
    QStringList reasons;

    [[nodiscard]] bool isSupported() const
    {
        return present && reasons.isEmpty();
    }

    static PlayPermissionStatic parse(const ScriptAbility &ability);
};

} // namespace rules

#endif
