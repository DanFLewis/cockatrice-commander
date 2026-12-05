#ifndef COCKATRICE_RULES_EFFECTS_EFFECT_STATIC_H
#define COCKATRICE_RULES_EFFECTS_EFFECT_STATIC_H

#include "../card_script.h"

#include <QMap>
#include <QString>
#include <QStringList>

namespace rules
{

/// The index an offered trigger token carries when it stands for a trigger of a resolved Effect (FX-S3) rather than
/// a `T:` line or a Saga chapter: `kEffectTriggerOfferBase + effectId * kEffectTriggerStride + ordinal`, where the
/// ordinal is the trigger's place in the effect's `Triggers$` list. Above every Saga chapter index.
constexpr int kEffectTriggerOfferBase = 100000;
constexpr int kEffectTriggerStride = 32; ///< also the cap on triggers one Effect may name

[[nodiscard]] inline bool isEffectTriggerOffer(int offeredIndex)
{
    return offeredIndex >= kEffectTriggerOfferBase;
}
[[nodiscard]] inline int effectTriggerOfferIndex(int effectId, int ordinal)
{
    return kEffectTriggerOfferBase + effectId * kEffectTriggerStride + ordinal;
}
[[nodiscard]] inline int effectIdOfOffer(int offeredIndex)
{
    return (offeredIndex - kEffectTriggerOfferBase) / kEffectTriggerStride;
}
[[nodiscard]] inline int effectOrdinalOfOffer(int offeredIndex)
{
    return (offeredIndex - kEffectTriggerOfferBase) % kEffectTriggerStride;
}

/// Parses the trigger line in an SVar an Effect's `Triggers$` names. An effect's triggers sit in the command zone
/// in Forge (`TriggerZones$ Command`); the server has no such zone, so that one parameter is dropped and the trigger
/// is judged like a watcher on a battlefield. Any other zone is kept and keeps the trigger manual.
[[nodiscard]] ScriptAbility effectTriggerLine(const QString &svarValue);

/// What an `Effect` link adds, as far as the server can run it: one static ability and/or triggers, held until end
/// of turn or (with triggers, `Duration$ Permanent`: an emblem) for the rest of the game.
struct EffectStaticSpec
{
    QStringList statics;   ///< the SVars `StaticAbilities$` names (one or several), empty for an effect with only triggers
    QList<ScriptAbility> abilities; ///< those SVars' static lines, parsed, in the same order
    QStringList replacements; ///< the SVars `ReplacementEffects$` names, each a replacement line the server applies
    QStringList triggers;  ///< the SVars `Triggers$` names, each a `Mode$` trigger line the server can offer
    bool permanent = false; ///< `Duration$ Permanent`: lasts for the rest of the game (only with triggers or replacements)
    /// FX-S4: `RememberObjects$` (Targeted, Self, Remembered or RememberedCard), the cards the effect's statics read as
    /// `IsRemembered`. Empty when the link remembers nothing.
    QString rememberObjects;
    /// `ExileOnMoved$ Zone`: the effect ends when a remembered card leaves that zone. `ForgetOnMoved$ Zone`: that card
    /// is dropped from the remembered set instead. Zone is Battlefield, Exile or Graveyard; empty when absent.
    QString exileOnMoved;
    QString forgetOnMoved;
    QStringList reasons;   ///< why the link can't be run; empty when it can

    [[nodiscard]] bool supported() const
    {
        return reasons.isEmpty() && (!statics.isEmpty() || !triggers.isEmpty() || !replacements.isEmpty());
    }

    /// FX-REPL: `ReplacementEffects$` names are supported when each line is a replacement the server applies for an
    /// effect (a global "would go to the graveyard, goes elsewhere instead" redirect); any other event or shape
    /// keeps the link manual with `replacement:<label>`. `StaticAbilities$` may name several statics when each one
    /// is evaluable; cost-change modes are not (the cost path is not read from effects).
    /// Reads @p link (`DB$ Effect | StaticAbilities$ Name | Triggers$ A,B`) against the face's @p svars. Supported:
    /// no `Duration$` or an end-of-turn one (`Permanent` too when there are triggers), at most one named static that a
    /// P/T, keyword or combat-restriction compute can evaluate, triggers whose mode and Execute chain the server
    /// can run, and no replacements, and remembered cards only as `RememberObjects$` (cards) read by the static. Reasons are stable keys (`param:Effect.X`, `static:...`,
    /// `trigger:...`).
    static EffectStaticSpec parse(const ScriptAbility &link, const QMap<QString, QString> &svars);
};

} // namespace rules

#endif
