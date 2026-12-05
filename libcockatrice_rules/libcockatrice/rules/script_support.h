#ifndef COCKATRICE_RULES_SCRIPT_SUPPORT_H
#define COCKATRICE_RULES_SCRIPT_SUPPORT_H

#include "card_script.h"

#include <QList>
#include <QString>
#include <QStringList>

namespace rules
{

/**
 * Decides what the server may automate on a card face (see docs/forge-rules.md, "Coverage").
 *
 * An ability (`A:` or `T:` line) is automated when everything its SubAbility$/Execute$ chain
 * uses is supported. The whole face stays manual when any `S:` or `R:` line is unsupported,
 * because those change the game continuously. Reasons are short `category:detail` strings that
 * the coverage tool counts, e.g. `api:Tap`, `param:DealDamage.DividedAsYouChoose`.
 */
struct AbilitySupport
{
    QString source; ///< `A:0`, `T:1`: line kind and index on the face.
    QString api;
    bool supported = false;
    QStringList reasons;
};

struct FaceSupport
{
    /// True when an unsupported static or replacement keeps the whole face manual.
    bool vetoed = false;
    QStringList vetoReasons;
    QList<AbilitySupport> abilities;

    /// The face can be automated at all and at least one of its abilities or statics runs.
    [[nodiscard]] bool anythingAutomated(const CardFace &face) const;
};

FaceSupport checkSupport(const CardFace &face);

/// What the server does with an `R:` line.
enum class ReplacementKind
{
    Unsupported,      ///< keeps the whole face manual
    SelfEntersTapped, ///< `Event$ Moved | ValidCard$ Card.Self | Destination$ Battlefield | ReplaceWith$ <SVar: DB$ Tap | Defined$ Self | ETB$ True>`
    SelfDoesntUntap   ///< `Event$ Untap | ValidCard$ Card.Self | ValidStepTurnToController$ You | Layer$ CantHappen`
};

/// Classifies @p replacement of @p face. Every key must be understood (or ignored); conditions
/// (`ConditionPresent$`, `ActiveZones$`, ...), sub-abilities and other ReplaceWith bodies are Unsupported.
ReplacementKind classifyReplacement(const CardFace &face, const ScriptAbility &replacement);

/// True for a Continuous static that adds, removes or sets types (AddType$, RemoveType$, SetType$,
/// RemoveCardTypes$, AddAllCreatureTypes$ and the like).
bool changesTypes(const ScriptAbility &ability);

/// Parameter keys that never change what a card does (AI hints, display text).
bool isIgnoredParam(const QString &key);

/// A `T:` line the server can offer when its card enters the battlefield: `Mode$ ChangesZone`,
/// `Destination$ Battlefield`, `ValidCard$ Card.Self`, and `Origin$` absent or `Any`.
bool isSelfEntersTrigger(const ScriptAbility &trigger);

} // namespace rules

#endif
