// Attach: the support side. The resolve side is game/effects/attach_handler.cpp in the network library.
// The Aura spell (`SP$ Attach` with one battlefield target) and the activated `AB$ Attach` (Equip included, read
// as one by AttachSpec::equipAsAbility) are automated here; Curses, moving an Aura and `DB$ Attach` steps stay manual.
// SorcerySpeed$ and ActivationLimit$ are advisory and never enforced.

#include "../attach_spec.h"
#include "../effect_registry.h"
#include "../target_spec.h"

namespace rules
{

namespace
{

QStringList checkAttach(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> allowed = {"ValidTgts", "SorcerySpeed", "ActivationLimit"};
    QStringList reasons = checkLinkParams(ability, allowed, playerChosen);
    if (ability.kind != QLatin1String("SP") && ability.kind != QLatin1String("AB")) {
        // Attach steps hung off another ability
        reasons.append(QStringLiteral("attach:not-a-spell"));
        return reasons;
    }
    AttachSpec::Ability parsed;
    if (!AttachSpec::parseAbility(nullptr, ability, parsed)) {
        reasons.append(QStringLiteral("attach:unparsed"));
        return reasons;
    }
    const QString valid = ability.param(QStringLiteral("ValidTgts")).trimmed();
    if (valid.isEmpty()) {
        reasons.append(QStringLiteral("targets:none"));
        return reasons;
    }
    if (TargetSpec::parse(valid).players != TargetSpec::None) {
        reasons.append(QStringLiteral("attach:player")); // Curses enchant a player
    }
    if (parsed.isCurse) {
        reasons.append(QStringLiteral("attach:curse"));
    }
    if (valid.contains(QLatin1String("inZone"))) {
        reasons.append(QStringLiteral("attach:zone")); // enchant a card in a graveyard or another zone
    }
    if (reasons.isEmpty() && !parsed.isSimple()) {
        reasons.append(QStringLiteral("attach:shape"));
    }
    return reasons;
}

} // namespace

void registerAttachChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkAttach;
    check.changesBoard = true;
    registry.add(QStringLiteral("Attach"), check);
}

} // namespace rules
