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
    static const QSet<QString> knownPhase = {"Phase",
                                             "ValidPlayer",
                                             "Execute",
                                             "TriggerZones",
                                             "OptionalDecider",
                                             "CheckSVar",
                                             "SVarCompare",
                                             "IsPresent",
                                             "PresentCompare",
                                             "PresentZone",
                                             "Condition",
                                             "CheckDefinedPlayer",
                                             "WerewolfTransformCondition",
                                             "WerewolfUntransformCondition"};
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
    // Forge spells the end step "End of Turn" and "End Of Turn".
    static const QHash<QString, int> phases = {{"Upkeep", 1},       {"Draw", 2},        {"Main1", 3},
                                               {"BeginCombat", 4},  {"EndCombat", 8},   {"Main2", 9},
                                               {"End of Turn", 10}, {"End Of Turn", 10}};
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
    } else if (who == QLatin1String("Opponent") || who == QLatin1String("Player.Opponent") ||
               who == QLatin1String("Player.Other")) {
        // Player.Other: any player but the trigger's controller, which is the opponents' phases.
        spec.player = TriggerSpec::PlayerFilter::Opponent;
    } else if (who == QLatin1String("Player.isMonarch")) {
        spec.player = TriggerSpec::PlayerFilter::Monarch;
    } else {
        // Player.EnchantedBy (a Curse's player) is unsupported: the table keeps no record of whom an Aura enchants.
        spec.unsupported.append(QStringLiteral("trigger-param:Phase.ValidPlayer"));
        ready = false;
    }
    const QString zones = trigger.param(QStringLiteral("TriggerZones")).trimmed();
    // A card in its owner's graveyard, exile or the command zone watches too (the offer loop walks those zones for the
    // zones a trigger names; TriggerSpec::watchZones carries them). A zone list may mix them with the battlefield.
    for (const QString &raw : zones.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const QString zone = raw.trimmed();
        if (zone != QLatin1String("Battlefield") && zone != QLatin1String("Graveyard") &&
            zone != QLatin1String("Exile") && zone != QLatin1String("Command")) {
            spec.unsupported.append(QStringLiteral("trigger-param:Phase.TriggerZones"));
            ready = false;
            break;
        }
    }
    // Werewolf: "if no spells were cast last turn" / "if a player cast two or more spells last turn"; the server
    // judges it from the spells the previous turn recorded.
    if (trigger.param(QStringLiteral("WerewolfTransformCondition")).trimmed() == QLatin1String("True")) {
        spec.werewolf = TriggerSpec::WerewolfCondition::NoSpellsLastTurn;
    } else if (trigger.param(QStringLiteral("WerewolfUntransformCondition")).trimmed() == QLatin1String("True")) {
        spec.werewolf = TriggerSpec::WerewolfCondition::TwoSpellsLastTurn;
    }
    if (trigger.has(QStringLiteral("CheckDefinedPlayer"))) {
        static const QHash<QString, TriggerSpec::DesignationCondition> designations = {
            {"You.isMonarch", TriggerSpec::DesignationCondition::YouAreMonarch},
            {"Opponent.isMonarch", TriggerSpec::DesignationCondition::OpponentIsMonarch},
            {"You.hasInitiative", TriggerSpec::DesignationCondition::YouHaveInitiative}};
        spec.designation = designations.value(trigger.param(QStringLiteral("CheckDefinedPlayer")).trimmed(),
                                              TriggerSpec::DesignationCondition::None);
        if (spec.designation == TriggerSpec::DesignationCondition::None) {
            spec.unsupported.append(QStringLiteral("trigger-param:Phase.CheckDefinedPlayer"));
            ready = false;
        }
    }
    spec.phaseReady = ready;
}

/// A phase began: the trigger names that phase and its player filter accepts the turn player. No card moved, so
/// there is no subject and no ValidCard$ to judge.
bool phaseMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    return spec.phase == context.phase &&
           !(spec.player == TriggerSpec::PlayerFilter::You && !context.controllerIsTurnPlayer) &&
           !(spec.player == TriggerSpec::PlayerFilter::Opponent && context.controllerIsTurnPlayer) &&
           !(spec.player == TriggerSpec::PlayerFilter::Monarch && !context.turnPlayerIsMonarch);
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
