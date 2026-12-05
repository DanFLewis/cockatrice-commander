// Mode$ DamageDone / DamageDoneOnce: parsed only (damage_done.h); the trigger stays manual behind
// `trigger:<Mode>` until the server slice that notes damage and offers these triggers removes the gate.

#include "damage_done.h"

#include "../script_support.h"
#include "../trigger_mode.h"

#include <QRegularExpression>
#include <QSet>

namespace rules
{

bool DamageParty::acceptsPlayer(bool controlledByYou) const
{
    if (any) {
        return true;
    }
    return anyPlayer || (you && controlledByYou) || (opponent && !controlledByYou);
}

namespace
{

/// False when an alternative can't be read; the card alternatives are then not trustworthy either.
bool parseParty(const QString &text, DamageParty &out)
{
    out = DamageParty();
    if (text.trimmed().isEmpty()) {
        return true;
    }
    out.any = false;
    QStringList cardTerms;
    bool ok = true;
    for (const QString &raw : text.split(QLatin1Char(','))) {
        const QString term = raw.trimmed();
        if (term == QLatin1String("Player")) {
            out.anyPlayer = true;
        } else if (term == QLatin1String("You")) {
            out.you = true;
        } else if (term == QLatin1String("Opponent") || term == QLatin1String("Player.Opponent")) {
            out.opponent = true;
        } else if (term.startsWith(QLatin1String("Player")) || term.startsWith(QLatin1String("You.")) ||
                   term.startsWith(QLatin1String("Opponent."))) {
            ok = false; // a player with a property (EnchantedBy, TriggeredDefendingPlayer, ...)
        } else if (!term.isEmpty()) {
            cardTerms.append(term);
        }
    }
    if (!cardTerms.isEmpty()) {
        out.cards = true;
        const QString joined = cardTerms.join(QLatin1Char(','));
        out.selfOnly = joined == QLatin1String("Card.Self");
        out.card = ValidSelector::parse(joined);
        // The attachment props are about the trigger's source, not the damage; a Forge source expression using
        // them is not something the server can judge yet. Emblems are not cards on the battlefield.
        static const QRegularExpression unjudged(QStringLiteral("EquippedBy|EnchantedBy|AttachedBy|Emblem"));
        if (!out.card.isSupported() || unjudged.match(joined).hasMatch()) {
            ok = false;
        }
    }
    return ok;
}

} // namespace

DamageDoneSpec DamageDoneSpec::parse(const ScriptAbility &trigger)
{
    DamageDoneSpec spec;
    spec.once = trigger.api == QLatin1String("DamageDoneOnce");
    const QString prefix = QStringLiteral("trigger-param:") + trigger.api + QLatin1Char('.');

    static const QSet<QString> known = {"Execute",     "OptionalDecider", "TriggerZones",
                                        "ValidSource", "ValidTarget",     "CombatDamage"};
    for (const auto &param : trigger.params) {
        const QString &key = param.first;
        if (isIgnoredParam(key) || key == QLatin1String("Secondary") || key == QLatin1String("Mode") ||
            known.contains(key)) {
            continue;
        }
        spec.unsupported.append(prefix + key);
    }

    const QString source = trigger.param(QStringLiteral("ValidSource")).trimmed();
    if (!parseParty(source, spec.source)) {
        spec.unsupported.append(QStringLiteral("trigger-valid:") + source);
    }
    const QString target = trigger.param(QStringLiteral("ValidTarget")).trimmed();
    if (!parseParty(target, spec.target)) {
        spec.unsupported.append(QStringLiteral("trigger-valid:") + target);
    }

    if (trigger.has(QStringLiteral("CombatDamage"))) {
        const QString combat = trigger.param(QStringLiteral("CombatDamage")).trimmed();
        if (combat == QLatin1String("True")) {
            spec.combat = Combat::Only;
        } else if (combat == QLatin1String("False")) {
            spec.combat = Combat::NonCombat;
        } else {
            spec.unsupported.append(prefix + QStringLiteral("CombatDamage"));
        }
    }
    if (trigger.has(QStringLiteral("OptionalDecider"))) {
        if (trigger.param(QStringLiteral("OptionalDecider")).trimmed() == QLatin1String("You")) {
            spec.optional = true;
        } else {
            spec.unsupported.append(prefix + QStringLiteral("OptionalDecider"));
        }
    }
    const QString zones = trigger.param(QStringLiteral("TriggerZones")).trimmed();
    if (!zones.isEmpty() && zones != QLatin1String("Battlefield")) {
        spec.unsupported.append(QStringLiteral("trigger-zone:TriggerZones.") + zones);
    }
    spec.execute = trigger.param(QStringLiteral("Execute")).trimmed();
    return spec;
}

namespace
{

void parseDamageDone(const ScriptAbility &trigger, TriggerSpec &spec)
{
    // Gate stays until the server slice that notes damage and offers these triggers (TRIG-S7b) removes it.
    spec.unsupported.append(QStringLiteral("trigger:") + trigger.api);
    spec.damageDone = DamageDoneSpec::parse(trigger);
    spec.optional = spec.damageDone.optional;
    spec.execute = spec.damageDone.execute;
    spec.unsupported.append(spec.damageDone.unsupported);
}

} // namespace

void registerDamageDoneTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("DamageDone");
    mode.apis = {QStringLiteral("DamageDone"), QStringLiteral("DamageDoneOnce")};
    mode.parse = parseDamageDone;
    registry.add(mode);
}

} // namespace rules
