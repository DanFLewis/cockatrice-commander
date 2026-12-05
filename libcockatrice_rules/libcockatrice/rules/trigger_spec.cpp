#include "trigger_spec.h"

#include "script_support.h"

#include <QRegularExpression>
#include <QSet>

namespace rules
{

TriggerSpec TriggerSpec::parse(const ScriptAbility &trigger)
{
    TriggerSpec spec;
    if (!trigger.isValid()) {
        spec.mode = QStringLiteral("(unparsed)");
        spec.unsupported.append(QStringLiteral("unparsed"));
        return spec;
    }
    spec.mode = trigger.api;
    if (trigger.api == QLatin1String("Phase")) {
        // Offered by the server when the turn reaches the phase (TRIG-S3b). Shapes it can't judge keep a
        // trigger-param:Phase.<Key> reason.
        spec.event = Event::Phase;
        bool ready = true;
        static const QSet<QString> knownPhase = {"Phase", "ValidPlayer", "Execute", "TriggerZones", "OptionalDecider"};
        for (const auto &param : trigger.params) {
            const QString &key = param.first;
            if (isIgnoredParam(key) || key == QLatin1String("Secondary")) {
                continue;
            }
            // "You may": declining the offered token is the choice, as for ChangesZone. Other deciders need a prompt.
            if (!knownPhase.contains(key) ||
                (key == QLatin1String("OptionalDecider") && param.second.trimmed() != QLatin1String("You"))) {
                spec.unsupported.append(QStringLiteral("trigger-param:Phase.") + key);
                ready = false;
            }
        }
        static const QHash<QString, int> phases = {{"Upkeep", 1},      {"Draw", 2},      {"Main1", 3},
                                                   {"BeginCombat", 4}, {"EndCombat", 8}, {"Main2", 9},
                                                   {"End of Turn", 10}};
        spec.phase = phases.value(trigger.param(QStringLiteral("Phase")).trimmed(), -1);
        if (spec.phase < 0) {
            spec.unsupported.append(QStringLiteral("trigger-param:Phase.Phase"));
            ready = false;
        }
        const QString who = trigger.param(QStringLiteral("ValidPlayer")).trimmed();
        if (who.isEmpty() || who == QLatin1String("Player")) {
            spec.player = PlayerFilter::Any;
        } else if (who == QLatin1String("You")) {
            spec.player = PlayerFilter::You;
        } else if (who == QLatin1String("Opponent")) {
            spec.player = PlayerFilter::Opponent;
        } else {
            spec.unsupported.append(QStringLiteral("trigger-param:Phase.ValidPlayer"));
            ready = false;
        }
        const QString zones = trigger.param(QStringLiteral("TriggerZones")).trimmed();
        if (!zones.isEmpty() && zones != QLatin1String("Battlefield")) {
            spec.unsupported.append(QStringLiteral("trigger-param:Phase.TriggerZones"));
            ready = false;
        }
        spec.phaseReady = ready;
        return spec;
    }
    if (trigger.api == QLatin1String("Attacks") || trigger.api == QLatin1String("AttackersDeclared")) {
        // Gate stays until the server slice that notes attackers and offers these triggers removes it.
        spec.unsupported.append(QStringLiteral("trigger:") + trigger.api);
        spec.event = Event::Attacks;
        spec.attacks = AttacksSpec::parse(trigger);
        spec.selfOnly = spec.attacks.selfOnly;
        spec.validCard = spec.attacks.attackers;
        spec.unsupported.append(spec.attacks.unsupported);
        return spec;
    }
    if (trigger.api == QLatin1String("SpellCast")) {
        parseSpellCast(trigger, spec);
        return spec;
    }
    if (trigger.api != QLatin1String("ChangesZone")) {
        spec.unsupported.append(QStringLiteral("trigger:") + trigger.api);
        return spec;
    }
    static const QSet<QString> known = {"Destination", "ValidCard", "Origin", "Execute", "OptionalDecider", "TriggerZones"};
    for (const auto &[key, value] : trigger.params) {
        if (isIgnoredParam(key) || key == QLatin1String("Secondary")) {
            continue;
        }
        if (!known.contains(key)) {
            spec.unsupported.append(QStringLiteral("trigger-param:ChangesZone.") + key);
        }
    }
    const QString destination = trigger.param(QStringLiteral("Destination")).trimmed();
    const QString origin = trigger.param(QStringLiteral("Origin"), QStringLiteral("Any")).trimmed();
    if (destination == QLatin1String("Battlefield")) {
        spec.event = Event::Entered;
        if (origin != QLatin1String("Any")) {
            spec.unsupported.append(QStringLiteral("trigger-zone:Origin.") + origin);
        }
    } else if (destination == QLatin1String("Graveyard") && origin == QLatin1String("Battlefield")) {
        spec.event = Event::Dies;
    } else if (destination == QLatin1String("Graveyard")) {
        spec.unsupported.append(QStringLiteral("trigger-zone:Origin.") + origin);
    } else {
        spec.unsupported.append(QStringLiteral("trigger-zone:Destination.") +
                                (destination.isEmpty() ? QStringLiteral("(none)") : destination));
        if (origin != QLatin1String("Any")) {
            spec.unsupported.append(QStringLiteral("trigger-zone:Origin.") + origin);
        }
    }
    const QString valid = trigger.param(QStringLiteral("ValidCard")).trimmed();
    spec.selfOnly = valid == QLatin1String("Card.Self");
    spec.validCard = ValidSelector::parse(valid);
    // The attachment props are about the source of an effect, not the card that moved, so they mean nothing here.
    static const QRegularExpression attachment(QStringLiteral("EquippedBy|EnchantedBy|AttachedBy"));
    if (valid.isEmpty() || !spec.validCard.isSupported() || attachment.match(valid).hasMatch()) {
        spec.unsupported.append(QStringLiteral("trigger-valid:") + (valid.isEmpty() ? QStringLiteral("(none)") : valid));
    }
    // Watchers sit on the battlefield. A card's own trigger names no zone; any other zone is for a later slice.
    const QString zones = trigger.param(QStringLiteral("TriggerZones")).trimmed();
    if (!zones.isEmpty() && zones != QLatin1String("Battlefield")) {
        spec.unsupported.append(QStringLiteral("trigger-zone:TriggerZones.") + zones);
    }
    if (trigger.has(QStringLiteral("OptionalDecider")) &&
        trigger.param(QStringLiteral("OptionalDecider")).trimmed() != QLatin1String("You")) {
        spec.unsupported.append(QStringLiteral("trigger-param:ChangesZone.OptionalDecider"));
    }
    return spec;
}

} // namespace rules
