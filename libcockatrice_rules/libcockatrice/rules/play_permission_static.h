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

/**
 * MAYLOOKAT-TOPLIB: a static that shows the top card of a library while its host is on the battlefield:
 * `S:Mode$ Continuous | Affected$ Card.TopLibrary[+YouCtrl|+YouOwn] | AffectedZone$ Library | MayLookAt$ You|Player`.
 *
 * `MayLookAt$ You` lets the host's controller look at the top card of their own library any time (the library's
 * "always look at top card" property). `MayLookAt$ Player` plays with it revealed to everyone ("always reveal top
 * card"). With no owner word the static covers every player's library. Anything else (a typed selector, another
 * zone, a remembered player, a condition, a host outside the battlefield) keeps a specific reason and stays manual.
 * Lines that also carry `MayPlay$` are read here for their look part; PlayPermissionStatic reads the play part.
 */
struct LookTopStatic
{
    enum class Show
    {
        Look,   ///< MayLookAt$ You: the controller looks
        Reveal, ///< MayLookAt$ Player: everyone sees it
    };
    bool present = false;
    Show show = Show::Look;
    bool allLibraries = false; ///< no YouCtrl/YouOwn: every player's library, not only the controller's
    QStringList reasons;

    [[nodiscard]] bool isSupported() const
    {
        return present && reasons.isEmpty();
    }

    static LookTopStatic parse(const ScriptAbility &ability);
};

} // namespace rules

#endif
