// Mode$ Phase: offered by the server when the turn reaches the phase (TRIG-S3b).

#include "../script_support.h"
#include "../trigger_mode.h"

#include <QHash>
#include <QSet>

namespace rules
{

namespace
{

/// Shapes the server can't judge keep a trigger-param:Phase.<Key> reason.
void parsePhase(const ScriptAbility &trigger, TriggerSpec &spec)
{
    spec.event = TriggerSpec::Event::Phase;
    bool ready = true;
    static const QSet<QString> knownPhase = {"Phase", "ValidPlayer", "Execute", "TriggerZones", "OptionalDecider",
                                           "CheckSVar", "SVarCompare"};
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
    // The gate is read by the one comparison parser the statics use, from a copy holding only these two keys.
    if (trigger.has(QStringLiteral("CheckSVar")) || trigger.has(QStringLiteral("SVarCompare"))) {
        ScriptAbility gate;
        gate.kind = QStringLiteral("Mode");
        gate.api = QStringLiteral("Continuous");
        for (const auto &param : trigger.params) {
            if (param.first == QLatin1String("CheckSVar") || param.first == QLatin1String("SVarCompare")) {
                gate.params.append(param);
            }
        }
        spec.gate = StaticCondition::parse(gate);
        if (!spec.gate.isSupported() || !spec.gate.hasSVarCheck) {
            spec.unsupported.append(QStringLiteral("trigger-param:Phase.CheckSVar"));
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
        spec.player = TriggerSpec::PlayerFilter::Any;
    } else if (who == QLatin1String("You")) {
        spec.player = TriggerSpec::PlayerFilter::You;
    } else if (who == QLatin1String("Opponent")) {
        spec.player = TriggerSpec::PlayerFilter::Opponent;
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
}

/// A phase began: the trigger names that phase and its player filter accepts the turn player. No card moved, so
/// there is no subject and no ValidCard$ to judge.
bool phaseMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    return spec.phase == context.phase &&
           !(spec.player == TriggerSpec::PlayerFilter::You && !context.controllerIsTurnPlayer) &&
           !(spec.player == TriggerSpec::PlayerFilter::Opponent && context.controllerIsTurnPlayer);
}

} // namespace

void registerPhaseTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("Phase");
    mode.apis = {QStringLiteral("Phase")};
    mode.parse = parsePhase;
    mode.checksChain = true;
    TriggerEventRule rule;
    rule.event = TriggerSpec::Event::Phase;
    rule.matches = phaseMatches;
    rule.subjectless = true;
    rule.defaultText = QStringLiteral("At the beginning of a step.");
    mode.events.append(rule);
    registry.add(mode);
}

} // namespace rules
