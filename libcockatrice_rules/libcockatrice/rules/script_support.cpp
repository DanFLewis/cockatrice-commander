#include "script_support.h"

#include "mana_ability.h"

#include "alt_cast_spec.h"
#include "attach_spec.h"
#include "choose_spec.h"
#include "cost_modifier.h"
#include "count_expr.h"
#include "combat_restriction.h"
#include "defined_spec.h"
#include "effect_registry.h"
#include "etb_counter.h"
#include "hand_size_static.h"
#include "untap_other_static.h"
#include "panharmonicon_static.h"
#include "keyword_grant.h"
#include "pt_static.h"
#include "repeat_each.h"
#include "replacement_spec.h"
#include "static_condition.h"
#include "target_spec.h"
#include "token_effect.h"
#include "trigger_mode.h"
#include "trigger_spec.h"
#include "unless_spec.h"
#include "valid_selector.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>

namespace rules
{

namespace
{

/// Effect APIs the first slices implement, with the parameters each understands. Kept to the
/// build order in docs/forge-rules.md. New API families register an EffectCheck instead
/// (effect_registry.h), which checkAbilityLink() consults before this table.
const QHash<QString, QSet<QString>> &supportedApis()
{
    static const QHash<QString, QSet<QString>> apis = {
        {"Draw", {"NumCards", "Defined"}},
        {"GainLife", {"LifeAmount", "Defined", "ValidTgts", "TargetMin", "TargetMax"}},
        {"LoseLife", {"LifeAmount", "Defined", "ValidTgts", "TargetMin", "TargetMax"}},
        // NoRegen ("can't be regenerated") is honoured by the resolver: such a creature is destroyed through a shield.
        {"DestroyAll", {"ValidCards", "NoRegen"}},
        {"Destroy", {"ValidTgts", "Defined", "NoRegen", "TargetMin", "TargetMax"}},
        {"ChangeZone", {"ValidTgts", "Origin", "Destination", "LibraryPosition", "TargetMin", "TargetMax"}},
        // Damage prevention is not modelled, so "can't be prevented" changes nothing.
        // DividedAsYouChoose: the caster divides the damage among the targets through a DIVIDE prompt.
        {"DealDamage", {"ValidTgts", "Defined", "NumDmg", "NoPrevention", "TargetMin", "TargetMax", "DividedAsYouChoose"}},
        {"DamageAll", {"ValidCards", "ValidPlayers", "NumDmg", "NoPrevention"}},
        // Fixed-size mill of the library's top cards into the graveyard (Destination$ other than the
        // graveyard is refused as an unknown param).
        // RememberMilled: the cards stay remembered for the later links of the same resolve (FLOW-R1).
        {"Mill", {"NumCards", "Defined", "ValidTgts", "TargetMin", "TargetMax", "RememberMilled"}},
        // Designations the server already tracks for Commander games (monarch, the initiative).
        {"BecomeMonarch", {"Defined"}},
        {"TakeInitiative", {"Defined"}},
        // Counters a spell on the stack (TargetType$ Spell only); remembered counters and so on are refused.
        // UnlessCost$ (COUNTER-UNLESS) is read by UnlessSpec, not here.
        {"Counter", {"ValidTgts", "TargetType", "Destination", "LibraryPosition", "TargetMin", "TargetMax"}},
        // Named counters on cards (Server_Card::counterIdForType); the player counters (poison, energy) are not.
        {"PutCounter", {"CounterType", "CounterNum", "Defined", "ValidTgts", "TargetMin", "TargetMax"}},
        {"RemoveCounter", {"CounterType", "CounterNum", "Defined", "ValidTgts", "TargetMin", "TargetMax"}},
        {"PutCounterAll", {"CounterType", "CounterNum", "ValidCards"}},
        // Until-end-of-turn buffs with fixed amounts and plain keywords; the server keeps them in EndOfTurnBuff.
        {"Pump", {"ValidTgts", "Defined", "NumAtt", "NumDef", "KW", "TargetMin", "TargetMax", "Duration"}},
        {"PumpAll", {"ValidCards", "NumAtt", "NumDef", "KW", "Duration"}},
        // Clears Forge's remembered/imprinted bookkeeping, which the server does not keep.
        {"Cleanup", {}},
        // Prompts (docs/forge-rules.md, step 4): the caster picks modes or a player.
        {"Charm", {"Choices", "CharmNum", "MinCharmNum"}},
        {"ChoosePlayer", {"Defined", "Choices", "ChoiceTitle"}},
        // Prompts, slice S2: the affected player picks the cards to discard from their hand (Mode$ TgtChoose
        // only) or the permanents to sacrifice. Sacrifice needs an explicit SacValid$ (Forge's default is Self).
        {"Discard", {"Mode", "NumCards", "Defined", "ValidTgts", "TargetMin", "TargetMax", "DiscardValid", "RememberDiscarded"}},
        {"Sacrifice", {"SacValid", "Amount", "Defined", "ValidTgts", "TargetMin", "TargetMax"}},
        // Parameters are judged by TokenEffect::parse; the allowed set here is unused.
        {"Token", {}},
    };
    return apis;
}

/// Parameters any ability may carry: chaining and costs. Costs are not paid or checked yet.
const QSet<QString> &commonParams()
{
    static const QSet<QString> params = {"Cost", "SubAbility", "Optional", "OptionalDecider",
                                         "ConditionCheckSVar", "ConditionSVarCompare", "ActivationZone"};
    return params;
}

/// Parameters whose value must be a plain integer until expressions (X, Count$...) exist.
const QSet<QString> &numericParams()
{
    static const QSet<QString> params = {"NumCards",   "LifeAmount", "NumDmg",     "AddPower", "AddToughness",
                                         "CharmNum",   "MinCharmNum", "CounterNum", "NumAtt",   "NumDef",
                                         "Amount", "DividedAsYouChoose"};
    return params;
}

bool isInteger(const QString &value)
{
    bool ok = false;
    value.toInt(&ok);
    return ok;
}

/// The effects that act on each of several targets, one arrow per target (TargetMin$ / TargetMax$ above 1).
bool takesSeveralTargets(const QString &api)
{
    return api == QLatin1String("DealDamage") || api == QLatin1String("Destroy") || api == QLatin1String("ChangeZone") ||
           api == QLatin1String("Fight") || api == QLatin1String("TargetOnly") || api == QLatin1String("Pump") || api == QLatin1String("Tap") ||
           api == QLatin1String("Untap") || api == QLatin1String("PutCounter") ||
           api == QLatin1String("MultiplyCounter") || api == QLatin1String("RemoveCounter");
}

/// The effects whose `Defined$` names cards (DefinedSpec) rather than players.
bool takesDefinedCards(const QString &api)
{
    return api == QLatin1String("Pump") || api == QLatin1String("Destroy") || api == QLatin1String("ChangeZone") ||
           api == QLatin1String("Animate") || api == QLatin1String("Fight") ||
           api == QLatin1String("GainControl") || api == QLatin1String("SetState") || api == QLatin1String("Tap") ||
           api == QLatin1String("Untap") || api == QLatin1String("PutCounter") ||
           api == QLatin1String("MultiplyCounter") || api == QLatin1String("RemoveCounter");
}

/// `Valid <selector>` forms of Defined$ for the effects that act on any number of permanents.
bool definedAllowsValid(const QString &api)
{
    return api == QLatin1String("Pump") || api == QLatin1String("Destroy");
}

/// Players a non-targeted effect may name with Defined$.
const QSet<QString> &supportedDefinedPlayers()
{
    static const QSet<QString> defined = {"You", "Player", "Player.Opponent", "Opponent"};
    return defined;
}

bool definedPlayerSupported(const QString &who, const TriggerScope &scope)
{
    if (supportedDefinedPlayers().contains(who) || isRememberedPlayer(who)) {
        return true; // RepeatEachPlayer: the player a RepeatEach iteration is on (repeat_each.h)
    }
    return (who == QLatin1String("TriggeredPlayer") && scope.hasTriggeredPlayer) ||
           (who == QLatin1String("TriggeredActivator") && scope.hasTriggeredActivator) ||
           (who == QLatin1String("TriggeredCardController") && scope.hasTriggeredCardController) ||
           (who == QLatin1String("TriggeredCardOwner") && scope.hasTriggeredCardOwner);
}

TriggerScope triggerScopeForEvent(TriggerSpec::Event event)
{
    TriggerScope scope;
    switch (event) {
        case TriggerSpec::Event::Entered:
            scope.hasTriggeredCard = true;
            scope.hasTriggeredCardController = true;
            break;
        case TriggerSpec::Event::Drawn:
            scope.hasTriggeredPlayer = true;
            break;
        case TriggerSpec::Event::SpellCast:
            scope.hasTriggeredActivator = true;
            break;
        case TriggerSpec::Event::LifeGained:
        case TriggerSpec::Event::LifeLost:
            scope.hasTriggeredPlayer = true;
            scope.hasLifeAmount = true;
            break;
        case TriggerSpec::Event::Discarded:
        case TriggerSpec::Event::Cycled:
            scope.hasTriggeredPlayer = true;
            scope.hasTriggeredCardOwner = true;
            break;
        case TriggerSpec::Event::Attacks:
        case TriggerSpec::Event::AttackerBlocked:
        case TriggerSpec::Event::AttackerBlockedByCreature:
        case TriggerSpec::Event::AttackerUnblocked:
        case TriggerSpec::Event::Taps:
        case TriggerSpec::Event::Untaps:
        case TriggerSpec::Event::Blocks:
        case TriggerSpec::Event::TapsForMana:
        case TriggerSpec::Event::TurnFaceUp:
        case TriggerSpec::Event::BecomeMonstrous:
        case TriggerSpec::Event::BecomesTarget:
        case TriggerSpec::Event::DamageDone:
            scope.hasTriggeredCardController = true;
            break;
        case TriggerSpec::Event::Dies:
        case TriggerSpec::Event::Sacrificed:
        case TriggerSpec::Event::ZoneChanged:
            scope.hasTriggeredCardController = true;
            scope.hasTriggeredCardOwner = true;
            break;
        default:
            break;
    }
    return scope;
}

bool isCounterApi(const QString &api)
{
    return api == QLatin1String("PutCounter") || api == QLatin1String("RemoveCounter") ||
           api == QLatin1String("PutCounterAll") || api == QLatin1String("MoveCounter");
}

/// Amount parameters the server can compute from the board when the effect resolves (X SVars, `Count$...`,
/// `Targeted$CardPower`), not only read as an integer.
const QSet<QString> &computedAmountParams()
{
    static const QSet<QString> params = {"NumCards", "LifeAmount", "NumDmg", "CounterNum", "NumAtt", "NumDef"};
    return params;
}

/// True when the non-integer amount @p value of @p key is one the server computes at resolve time.
bool amountIsComputable(const ScriptAbility &ability, const QString &key, const QString &value,
                        const QMap<QString, QString> *svars, const TriggerScope &triggerScope, bool hasTarget)
{
    if (!svars || !computedAmountParams().contains(key)) {
        return false;
    }
    const CountExpr expr = CountExpr::parseAmount(value, *svars);
    if (!expr.isSupported()) {
        return false;
    }
    if (expr.usesTriggerLifeAmount() && !triggerScope.hasLifeAmount) {
        return false;
    }
    // A count of the target needs an arrow to a card, either on this link or an earlier link in the chain.
    return !expr.usesTarget() || hasTarget || ability.has(QStringLiteral("ValidTgts"));
}

/// A `TargetMax$` that is not an integer: an amount expression the server evaluates at resolve (`X`, `Count$...`).
bool targetMaxIsComputable(const ScriptAbility &ability, const QString &value, const QMap<QString, QString> *svars)
{
    if (!svars || !ability.has(QStringLiteral("ValidTgts"))) {
        return false;
    }
    const CountExpr expr = CountExpr::parseAmount(value, *svars);
    return expr.isSupported() && !expr.usesTarget();
}

void checkParams(const ScriptAbility &ability, const QSet<QString> &allowed, QStringList &reasons, bool playerChosen,
                 const QMap<QString, QString> *svars = nullptr, const TriggerScope &triggerScope = {},
                 bool hasTarget = false)
{
    if (ability.api == QLatin1String("Token")) {
        const TokenEffect token = TokenEffect::parse(ability, svars);
        reasons.append(token.unsupported);
        if (token.ownerIsTargetedController && !hasTarget) {
            reasons.append(QStringLiteral("token-owner:TargetedController"));
        }
        if (!token.amountExpr.isEmpty() && svars &&
            CountExpr::parseAmount(token.amountExpr, *svars).usesTriggerLifeAmount() && !triggerScope.hasLifeAmount) {
            reasons.append(QStringLiteral("expr:Token.TokenAmount"));
        }
        return;
    }
    const bool targetAvailable = hasTarget || ability.has(QStringLiteral("ValidTgts"));
    auto playerSupported = [&](const QString &who) {
        return definedPlayerSupported(who, triggerScope) ||
               (who == QLatin1String("TargetedController") && targetAvailable);
    };
    for (const auto &[key, value] : ability.params) {
        if (ability.kind != QLatin1String("AB") &&
            (key == QLatin1String("ActivationLimit") || key == QLatin1String("SorcerySpeed"))) {
            // ACTIVATION-LIMIT: enforced only where an activated ability is activated
            reasons.append(QStringLiteral("param:%1.%2").arg(ability.api, key));
            continue;
        }
        if (isIgnoredParam(key)) {
            continue;
        }
        if (ability.api == QLatin1String("Cleanup")) {
            continue; // every Cleanup parameter clears state the server does not keep
        }
        if ((key == QLatin1String("TargetMax") && value.trimmed() != QLatin1String("1")) ||
            (key == QLatin1String("TargetMin") && value.trimmed() != QLatin1String("0") &&
             value.trimmed() != QLatin1String("1"))) {
            // Several arrows are read for the effects that act on each target. TargetMax may also be an amount the
            // server works out when the spell resolves (`X`, `Count$...`); anything else stays manual (targets:many).
            bool countOk = takesSeveralTargets(ability.api) && isInteger(value) && value.trimmed().toInt() >= 1;
            if (takesSeveralTargets(ability.api) && key == QLatin1String("TargetMax") && !isInteger(value)) {
                countOk = targetMaxIsComputable(ability, value, svars);
            }
            const QString maxText = ability.has(QStringLiteral("TargetMax")) ? ability.param(QStringLiteral("TargetMax")).trimmed()
                                                                             : QStringLiteral("1");
            if (countOk && isInteger(maxText) && ability.param(QStringLiteral("TargetMin")).trimmed().toInt() > maxText.toInt()) {
                countOk = false;
            }
            if (!countOk) {
                reasons.append(QStringLiteral("targets:many"));
            }
            continue;
        }
        if ((key == QLatin1String("TargetsWithSameController") || key == QLatin1String("TargetsWithDifferentControllers") ||
             key == QLatin1String("TargetUnique")) &&
            takesSeveralTargets(ability.api)) {
            // Checked when the targets are read (findTargets); TargetUnique holds for one link by itself.
            if (key != QLatin1String("TargetUnique") && value.trimmed() != QLatin1String("True")) {
                reasons.append(QStringLiteral("param:%1.%2").arg(ability.api, key));
            }
            continue;
        }
        if (key == QLatin1String("Optional") && value.trimmed() != QLatin1String("True")) {
            reasons.append(QStringLiteral("param:%1.Optional").arg(ability.api));
            continue;
        }
        if (key == QLatin1String("OptionalDecider") && value.trimmed() != QLatin1String("You")) {
            reasons.append(QStringLiteral("param:%1.OptionalDecider").arg(ability.api));
            continue;
        }
        if (key == QLatin1String("ConditionCheckSVar")) {
            const CountExpr expr = svars ? CountExpr::parseAmount(value, *svars) : CountExpr();
            const bool ok = expr.isSupported() &&
                            (!expr.usesTriggerLifeAmount() || triggerScope.hasLifeAmount) &&
                            (!expr.usesTarget() || targetAvailable);
            if (!ok) {
                reasons.append(QStringLiteral("param:%1.ConditionCheckSVar").arg(ability.api));
            }
            continue;
        }
        if (key == QLatin1String("ConditionSVarCompare")) {
            ConditionCompare cmp;
            bool ok = ability.has(QStringLiteral("ConditionCheckSVar")) && ConditionCompare::parse(value, cmp);
            if (ok && !cmp.operandSVar.isEmpty()) {
                const CountExpr rhs = svars ? CountExpr::parseAmount(cmp.operandSVar, *svars) : CountExpr();
                ok = rhs.isSupported() && (!rhs.usesTriggerLifeAmount() || triggerScope.hasLifeAmount) &&
                     (!rhs.usesTarget() || targetAvailable);
            }
            if (!ok) {
                reasons.append(QStringLiteral("param:%1.ConditionSVarCompare").arg(ability.api));
            }
            continue;
        }
        if (key == QLatin1String("Choices") && ability.api == QLatin1String("ChoosePlayer")) {
            if (value.trimmed() != QLatin1String("Player") && value.trimmed() != QLatin1String("Player.Opponent")) {
                reasons.append(QStringLiteral("valid:ChoosePlayer.") + value.trimmed());
            }
            continue;
        }
        if (key == QLatin1String("Defined") && ability.api == QLatin1String("ChoosePlayer")) {
            if (value.trimmed() != QLatin1String("You")) {
                reasons.append(QStringLiteral("defined:ChoosePlayer.") + value.trimmed());
            }
            continue;
        }
        // The permanent whose entering set a trigger off is read by the counter branch below, not by DefinedSpec.
        const bool triggeredCounterForm =
            isCounterApi(ability.api) && ability.api == QLatin1String("PutCounter") && triggerScope.hasTriggeredCard &&
            (value.trimmed() == QLatin1String("TriggeredCard") || value.trimmed() == QLatin1String("TriggeredCardLKICopy"));
        if (key == QLatin1String("Defined") && allowed.contains(key) && takesDefinedCards(ability.api) &&
            !triggeredCounterForm) {
            // DEFINED-S1: the subject is a card the server finds from the form (defined_spec.h).
            reasons.append(DefinedSpec::parse(value).reasons(ability.api, definedAllowsValid(ability.api)));
            if (ability.has(QStringLiteral("ValidTgts")) && ability.api != QLatin1String("Fight")) {
                reasons.append(QStringLiteral("defined:%1.with-ValidTgts").arg(ability.api));
            }
            continue;
        }
        if (key == QLatin1String("Defined") && allowed.contains(key) && value.trimmed() == QLatin1String("ChosenPlayer")) {
            if (!playerChosen) {
                reasons.append(QStringLiteral("defined:%1.ChosenPlayer").arg(ability.api));
            }
            continue;
        }
        if (key == QLatin1String("Choices") && ability.api == QLatin1String("Charm")) {
            continue; // the mode SVars are checked as chains
        }
        if (key == QLatin1String("Defined") && allowed.contains(key) && isCounterApi(ability.api)) {
            // Counters go on cards, so only the effect's own permanent can be named without a target.
            const QString who = value.trimmed();
            const bool triggeredCard = (who == QLatin1String("TriggeredCard") || who == QLatin1String("TriggeredCardLKICopy")) &&
                                       triggerScope.hasTriggeredCard && ability.api == QLatin1String("PutCounter");
            if (who != QLatin1String("Self") && !triggeredCard) {
                reasons.append(QStringLiteral("defined:%1.%2").arg(ability.api, value.trimmed()));
            }
            continue;
        }
        if (key == QLatin1String("Defined") && ability.api == QLatin1String("Sacrifice") &&
            !ability.has(QStringLiteral("SacValid")) && value.trimmed() == QLatin1String("Self")) {
            continue; // no SacValid$: the Defined card (Self) is what is sacrificed
        }
        if (key == QLatin1String("Defined") && allowed.contains(key) &&
            !playerSupported(value.trimmed())) {
            reasons.append(QStringLiteral("defined:%1.%2").arg(ability.api, value.trimmed()));
            continue;
        }
        if (key == QLatin1String("ValidPlayers") && allowed.contains(key)) {
            if (!playerSupported(value.trimmed())) {
                reasons.append(QStringLiteral("defined:%1.%2").arg(ability.api, value.trimmed()));
            }
            continue;
        }
        if (key == QLatin1String("Mode") && ability.api == QLatin1String("Discard")) {
            // Hand: each affected player discards their whole hand, nothing to choose (wheels).
            // Random: the server's RNG picks. RevealYouChoose/LookYouChoose/YouChoose: the controller picks.
            static const QSet<QString> modes = {"TgtChoose",       "Hand",      "Random",
                                                "RevealYouChoose", "LookYouChoose", "YouChoose"};
            if (!modes.contains(value.trimmed())) {
                reasons.append(QStringLiteral("param:Discard.Mode"));
            }
            continue;
        }
        if ((key == QLatin1String("ValidCards") || key == QLatin1String("DiscardValid") ||
             key == QLatin1String("SacValid")) &&
            allowed.contains(key)) {
            for (const QString &part : ValidSelector::parse(value).unsupported) {
                reasons.append(QStringLiteral("valid:") + part);
            }
            continue;
        }
        if (key == QLatin1String("ValidTgts") && allowed.contains(key)) {
            const bool allowX = svars && svars->contains(QStringLiteral("X")) &&
                                CountExpr::parseAmount(QStringLiteral("X"), *svars).isSupported();
            for (const QString &part : TargetSpec::parse(value, allowX).unsupported) {
                reasons.append(QStringLiteral("valid:") + part);
            }
            continue;
        }
        if (key == QLatin1String("Duration") && allowed.contains(key) &&
            (ability.api == QLatin1String("Pump") || ability.api == QLatin1String("PumpAll"))) {
            // DURATIONS-PUMP: Permanent and UntilYourNextTurn run; every other duration stays manual.
            const QString duration = value.trimmed();
            if (duration != QLatin1String("Permanent") && duration != QLatin1String("UntilYourNextTurn")) {
                reasons.append(QStringLiteral("param:%1.Duration").arg(ability.api));
            }
            continue;
        }
        if (key == QLatin1String("KW") && allowed.contains(key)) {
            QStringList unsupported;
            pumpKeywords(value, &unsupported);
            for (const QString &keyword : unsupported) {
                reasons.append(QStringLiteral("pump-param:KW.") + keyword);
            }
            continue;
        }
        if (key == QLatin1String("LibraryPosition") && allowed.contains(key) && value.trimmed() != QLatin1String("0") &&
            value.trimmed() != QLatin1String("-1")) {
            reasons.append(QStringLiteral("expr:%1.%2").arg(ability.api, key));
            continue;
        }
        if (key == QLatin1String("DividedAsYouChoose") && allowed.contains(key) && !ability.has(QStringLiteral("ValidTgts"))) {
            reasons.append(QStringLiteral("param:%1.%2").arg(ability.api, key)); // only divided among targets
        } else if (!allowed.contains(key) && !commonParams().contains(key)) {
            reasons.append(QStringLiteral("param:%1.%2").arg(ability.api, key));
        } else if (numericParams().contains(key) && !isInteger(value) &&
                   !amountIsComputable(ability, key, value, svars, triggerScope, hasTarget)) {
            reasons.append(QStringLiteral("expr:%1.%2").arg(ability.api, key));
        }
    }
}

/// What a single-target effect can target and where it moves things. Targets come from arrows,
/// which give one target per spell (docs/forge-rules.md, build order step 5).
void checkTargets(const ScriptAbility &ability, QStringList &reasons)
{
    const QString &api = ability.api;
    const bool moves = api == QLatin1String("Destroy") || api == QLatin1String("ChangeZone") ||
                       api == QLatin1String("Pump");
    const bool damages = api == QLatin1String("DealDamage");
    if (isCounterApi(api)) {
        const QString type = ability.param(QStringLiteral("CounterType")).trimmed();
        if (type.isEmpty() || type == QLatin1String("Any") || type == QLatin1String("All")) {
            reasons.append(QStringLiteral("counter:%1.type").arg(api));
        }
        if (api == QLatin1String("PutCounterAll")) {
            if (!ability.has(QStringLiteral("ValidCards"))) {
                reasons.append(QStringLiteral("valid:PutCounterAll.nothing-valid"));
            }
            return;
        }
        if (!ability.has(QStringLiteral("ValidTgts"))) {
            if (!ability.has(QStringLiteral("Defined"))) {
                reasons.append(QStringLiteral("targets:none"));
            }
        } else if (TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
            reasons.append(QStringLiteral("valid:Player"));
        }
        return;
    }
    if (api == QLatin1String("DamageAll")) {
        if (!ability.has(QStringLiteral("NumDmg"))) {
            reasons.append(QStringLiteral("expr:DamageAll.NumDmg"));
        }
        if (!ability.has(QStringLiteral("ValidCards")) && !ability.has(QStringLiteral("ValidPlayers"))) {
            reasons.append(QStringLiteral("damage:DamageAll.nothing-valid"));
        }
        return;
    }
    if (!ability.has(QStringLiteral("ValidTgts"))) {
        if ((moves && !(takesDefinedCards(api) && ability.has(QStringLiteral("Defined")))) ||
            (damages && !ability.has(QStringLiteral("Defined")))) {
            reasons.append(QStringLiteral("targets:none"));
        }
        if (damages && !ability.has(QStringLiteral("NumDmg"))) {
            reasons.append(QStringLiteral("expr:DealDamage.NumDmg"));
        }
    } else {
        const TargetSpec spec = TargetSpec::parse(ability.param(QStringLiteral("ValidTgts")));
        if (moves && spec.players != TargetSpec::None) {
            reasons.append(QStringLiteral("valid:Player"));
        }
        if (damages && !ability.has(QStringLiteral("NumDmg"))) {
            reasons.append(QStringLiteral("expr:DealDamage.NumDmg"));
        }
        if (api == QLatin1String("GainLife") || api == QLatin1String("LoseLife") || api == QLatin1String("Mill") ||
            api == QLatin1String("Discard") || api == QLatin1String("Sacrifice")) {
            for (const QString &term : spec.cardTerms) {
                reasons.append(QStringLiteral("valid:") + term);
            }
        }
    }
    // No SacValid$ sacrifices the Defined card, which only Self (the default) is read as: the source itself.
    if (api == QLatin1String("Sacrifice") && !ability.has(QStringLiteral("SacValid")) &&
        (ability.has(QStringLiteral("ValidTgts")) ||
         (ability.has(QStringLiteral("Defined")) && ability.param(QStringLiteral("Defined")).trimmed() != QLatin1String("Self")))) {
        reasons.append(QStringLiteral("param:Sacrifice.SacValid-missing"));
    }
    if (api == QLatin1String("Discard") && !ability.has(QStringLiteral("Mode"))) {
        reasons.append(QStringLiteral("param:Discard.Mode"));
    }
    if (api == QLatin1String("Mill") && !ability.has(QStringLiteral("NumCards"))) {
        reasons.append(QStringLiteral("expr:Mill.NumCards"));
    }
    if (api == QLatin1String("Counter")) {
        if (!ability.has(QStringLiteral("ValidTgts"))) {
            reasons.append(QStringLiteral("targets:none"));
        } else if (TargetSpec::parse(ability.param(QStringLiteral("ValidTgts"))).players != TargetSpec::None) {
            reasons.append(QStringLiteral("valid:Player"));
        }
        // Countering an activated or triggered ability is not automated; only spells are.
        const QString targetType = ability.param(QStringLiteral("TargetType")).trimmed();
        if (targetType != QLatin1String("Spell")) {
            reasons.append(QStringLiteral("targets:Counter.TargetType.") + targetType);
        }
        static const QSet<QString> counterDestinations = {"Graveyard", "Exile", "Hand", "Library"};
        if (ability.has(QStringLiteral("Destination")) &&
            !counterDestinations.contains(ability.param(QStringLiteral("Destination")).trimmed())) {
            reasons.append(QStringLiteral("zone:Counter.Destination.") + ability.param(QStringLiteral("Destination")).trimmed());
        }
    }
    if (api == QLatin1String("ChangeZone")) {
        static const QSet<QString> destinations = {"Graveyard", "Exile", "Hand", "Library"};
        const QString origin = ability.param(QStringLiteral("Origin"), QStringLiteral("(none)")).trimmed();
        const QString destination = ability.param(QStringLiteral("Destination"), QStringLiteral("(none)")).trimmed();
        if (origin != QLatin1String("Battlefield")) {
            reasons.append(QStringLiteral("zone:ChangeZone.Origin.") + origin);
        }
        if (!destinations.contains(destination)) {
            reasons.append(QStringLiteral("zone:ChangeZone.Destination.") + destination);
        }
    }
}

/// What earlier links of a chain have changed, so a later choice (Discard from hand, Sacrifice from the
/// battlefield) that depends on it is known to be unaskable up front. Holds the first API to change each.
struct ChainFlow
{
    QString hand;
    QString board;
    bool remembers = false;        ///< an earlier link of the chain remembers cards (`Remember...$`)
    bool insideSpellCast = false;  ///< the chain is the Execute$ of a Mode$ SpellCast trigger
    bool hasRememberedCmc = false; ///< an ImmediateTrigger carried TriggeredCardLKICopy's mana value into this chain
    QString earlier;               ///< the first earlier link that may change the board, a hand or a count (Branch reads counts up front)
};

/// Checks one ability and everything it chains into through SubAbility$. @p targeted counts the
/// links with targets; arrows can only supply one.
void checkChain(const CardFace &face,
                const ScriptAbility &ability,
                QStringList &reasons,
                int &targeted,
                bool &playerChosen,
                ChainFlow &flow,
                int depth = 0,
                const TriggerScope &triggerScope = {})
{
    if (depth > 16) {
        reasons.append(QStringLiteral("chain:too-deep"));
        return;
    }
    if (!ability.isValid()) {
        reasons.append(QStringLiteral("unparsed"));
        return;
    }
    reasons.append(checkAbilityLink(ability, playerChosen, &face.svars, triggerScope, targeted > 0));
    if (ability.api == QLatin1String("ChoosePlayer")) {
        playerChosen = true;
    }
    // BRANCH-SUB: the resolver works the condition out before any link runs, so a Branch after an effect that may
    // change what it counts stays manual.
    if (ability.api == QLatin1String("Branch") && !flow.earlier.isEmpty()) {
        reasons.append(QStringLiteral("branch:after-") + flow.earlier);
    }
    if (flow.earlier.isEmpty() && ability.api != QLatin1String("TargetOnly") && ability.api != QLatin1String("ChoosePlayer") &&
        ability.api != QLatin1String("Cleanup")) {
        flow.earlier = ability.api.toLower();
    }
    {
        // The planner reads hands and battlefields before any link runs, so a pick that depends on an
        // earlier link's outcome (Draw then Discard) can't be asked and stays manual.
        const QString &api = ability.api;
        const QString name = api.toLower();
        const EffectCheck *registered = EffectRegistry::instance().find(api);
        if (api == QLatin1String("Discard") && !flow.hand.isEmpty()) {
            reasons.append(QStringLiteral("prompt:after-") + flow.hand);
        }
        if (api == QLatin1String("Sacrifice") && !flow.board.isEmpty()) {
            reasons.append(QStringLiteral("prompt:after-") + flow.board);
        }
        // A Draw doesn't count: the resolve knows the library's top cards, so it asks a later hand pick
        // against the hand as the draw will leave it.
        if ((api == QLatin1String("ChangeZone") || api == QLatin1String("Discard") ||
             (registered && registered->changesHand)) &&
            flow.hand.isEmpty()) {
            flow.hand = name;
        }
        if ((api == QLatin1String("ChangeZone") || api == QLatin1String("Destroy") ||
             api == QLatin1String("DestroyAll") || api == QLatin1String("Token") ||
             api == QLatin1String("DealDamage") || api == QLatin1String("DamageAll") ||
             api == QLatin1String("Sacrifice") || (registered && registered->changesBoard)) &&
            flow.board.isEmpty()) {
            flow.board = name;
        }
    }
    if (ability.api == QLatin1String("Charm")) {
        // Each mode is checked on its own; which one runs is only known after the caster picks,
        // and the one-arrow rule is enforced then.
        const QStringList modes = ability.param(QStringLiteral("Choices")).split(',', Qt::SkipEmptyParts);
        if (modes.isEmpty()) {
            reasons.append(QStringLiteral("param:Charm.Choices"));
        }
        for (const QString &mode : modes) {
            const QString name = mode.trimmed();
            if (!face.svars.contains(name)) {
                reasons.append(QStringLiteral("svar-missing:") + name);
                continue;
            }
            int modeTargeted = 0;
            bool modeChosen = playerChosen;
            ChainFlow modeFlow = flow;
            checkChain(face, ScriptAbility::parse(face.svars.value(name)), reasons, modeTargeted, modeChosen,
                       modeFlow, depth + 1, triggerScope);
            if (flow.hand.isEmpty()) {
                flow.hand = modeFlow.hand;
            }
            if (flow.board.isEmpty()) {
                flow.board = modeFlow.board;
            }
        }
    }
    if (ability.has(QStringLiteral("ValidTgts"))) {
        const TargetSpec xSpec = TargetSpec::parse(ability.param(QStringLiteral("ValidTgts")), true);
        if (xSpec.cards.usesX() && face.svars.contains(QStringLiteral("X")) &&
            CountExpr::parseAmount(QStringLiteral("X"), face.svars).usesTriggerRememberedCmc() &&
            !flow.hasRememberedCmc) {
            reasons.append(QStringLiteral("valid:cmcLEX"));
        }
    }
    if (ability.api == QLatin1String("ImmediateTrigger")) {
        if (ability.param(QStringLiteral("ConditionDefined")).trimmed() == QLatin1String("Remembered") &&
            !flow.remembers) {
            reasons.append(QStringLiteral("param:ImmediateTrigger.ConditionDefined"));
        }
        const bool carriesSpellCmc =
            ability.param(QStringLiteral("RememberObjects")).trimmed() == QLatin1String("TriggeredCardLKICopy");
        if (carriesSpellCmc && !flow.insideSpellCast) {
            reasons.append(QStringLiteral("param:ImmediateTrigger.RememberObjects"));
        }
        const QString execute = ability.param(QStringLiteral("Execute")).trimmed();
        if (!execute.isEmpty() && face.svars.contains(execute)) {
            int refTargeted = 0;
            bool refChosen = false;
            ChainFlow refFlow;
            refFlow.hasRememberedCmc = carriesSpellCmc && flow.insideSpellCast;
            checkChain(face, ScriptAbility::parse(face.svars.value(execute)), reasons, refTargeted, refChosen, refFlow,
                       depth + 1);
        }
    }
    if (ability.api == QLatin1String("Play") && !flow.remembers) {
        reasons.append(QStringLiteral("param:Play.nothing-remembered"));
    }
    if (takesDefinedCards(ability.api) && ability.has(QStringLiteral("Defined"))) {
        // DEFINED-S1: `Targeted` needs an earlier link with an arrow; `Remembered` an earlier link that remembers.
        const DefinedSpec defined = DefinedSpec::parse(ability.param(QStringLiteral("Defined")));
        if (defined.needsTarget() && targeted == 0) {
            reasons.append(QStringLiteral("defined:%1.%2-without-target").arg(ability.api, defined.form));
        }
        // ChangeZone keeps its own Remembered handling (checkChangeZoneRemembered, refusing at resolve time).
        if (defined.needsRemembered() && !flow.remembers && ability.api != QLatin1String("ChangeZone")) {
            reasons.append(QStringLiteral("defined:%1.Remembered-without-producer").arg(ability.api));
        }
    }
    for (const auto &[key, value] : ability.params) {
        if (key.startsWith(QLatin1String("Remember")) && value.trimmed() != QLatin1String("False")) {
            flow.remembers = true;
        }
    }
    if (ability.api == QLatin1String("ChangeZone") &&
        ability.param(QStringLiteral("DefinedPlayer")).trimmed() == QLatin1String("TargetedController") &&
        targeted == 0) {
        reasons.append(QStringLiteral("param:ChangeZone.DefinedPlayer"));
    }
    if (ability.has(QStringLiteral("ValidTgts"))) {
        ++targeted; // TGT-LINKS: each targeted link gets its own arrows (split by order or by a pick)
    }

    const QString sub = ability.param(QStringLiteral("SubAbility"));
    if (sub.isEmpty()) {
        return;
    }
    if (!face.svars.contains(sub)) {
        reasons.append(QStringLiteral("svar-missing:") + sub);
        return;
    }
    checkChain(face, ScriptAbility::parse(face.svars.value(sub)), reasons, targeted, playerChosen, flow, depth + 1,
               triggerScope);
}

/// Keywords a static may grant while the server can still run the card: the ones combat reads, plus the
/// plain ones that change nothing it checks. Hexproof, Shroud, a fixed Ward, Flash, Convoke and the plain trigger keywords are shown on the card but
/// target legality does not read granted keywords yet (KW-S2c), so the server does not enforce them.
bool isGrantableKeyword(const QString &keyword)
{
    static const QSet<QString> grantable = {"Flying",       "Reach",   "Trample",       "Deathtouch", "Lifelink",
                                            "First Strike", "Double Strike", "Vigilance", "Menace",  "Haste",
                                            "Defender",     "Indestructible", "Hexproof", "Shroud",
                                            "Flash",        "Convoke", "Cascade", "Exalted", "Prowess", "Melee"};
    return grantable.contains(keyword) || isFixedWard(keyword);
}

void checkStatic(const CardFace &face, const ScriptAbility &ability, QStringList &reasons)
{
    if (!ability.isValid()) {
        reasons.append(QStringLiteral("unparsed"));
        return;
    }
    // A combat restriction the server reports as advisory issues (CR-S2): supported ones don't veto the card.
    // Conditional and unknown Target$ ones are unsupported and fall through to the veto below.
    if (const CombatRestriction combat = CombatRestriction::parse(ability); combat.isSupported()) {
        // COMBAT-RESTRICT-2: the combat part is applied; the other modes of a combined Mode$ stay manual.
        for (const QString &mode : combat.manualModes) {
            reasons.append(QStringLiteral("static:mode.") + mode);
        }
        return;
    }
    // Hand-size continuous statics (SetMaxHandSize$ / RaiseMaxHandSize$): applied during cleanup.
    if (HandSizeStatic::parse(ability).isSupported()) {
        return;
    }
    // UntapOtherPlayer: the server untaps the matching permanents when another player's turn begins.
    if (ability.api == QLatin1String("UntapOtherPlayer")) {
        for (const QString &reason : UntapOtherStatic::parse(ability).reasons) {
            reasons.append(QStringLiteral("static:UntapOtherPlayer:") + reason);
        }
        return;
    }
    // Panharmonicon: the server offers a matching "enters" trigger one more time (offerTriggers).
    if (PanharmoniconStatic::parse(ability).isSupported()) {
        return;
    }
    // COST-S1: ReduceCost / RaiseCost are priced by the server when it plans a payment (CostPayer); one it can
    // read is supported, one it can't stays manual with the part that is unreadable.
    if (CostModifier::isCostModifier(ability)) {
        const CostModifier mod = CostModifier::parse(ability, face.svars);
        QStringList why = mod.reasons;
        if (mod.activator == CostModifier::Activator::Other) {
            why.append(QStringLiteral("activator:") + mod.activatorText);
        }
        if (mod.applies == CostModifier::Applies::Spell && !mod.validSpell.isEmpty()) {
            why.append(QStringLiteral("validSpell:") + mod.validSpell);
        }
        why.removeDuplicates();
        if (why.isEmpty()) {
            return;
        }
        for (const QString &reason : why) {
            reasons.append(QStringLiteral("static:") + ability.api + QLatin1Char(':') + reason);
        }
        return;
    }
    // ALT-COST: an alternative cost the payer picks in Command_PayCost (alt_cost); one it can read is supported, one it
    // can't stays manual with the part that is unreadable. The Activated.* forms (Unearth) are not this.
    if (ability.api == QLatin1String("AlternativeCost") && ability.kind == QLatin1String("Mode") &&
        ability.param(QStringLiteral("ValidSA")).trimmed().startsWith(QLatin1String("Spell"))) {
        const AlternativeCostStatic alt = AlternativeCostStatic::parse(ability, face.svars);
        if (alt.isSupported()) {
            return;
        }
        for (const QString &reason : alt.reasons) {
            reasons.append(QStringLiteral("static:AlternativeCost:") + reason);
        }
        return;
    }
    if (ability.api != QLatin1String("Continuous")) {
        reasons.append(QStringLiteral("static:") + ability.api);
        return;
    }
    // Additive P/T, and a card's own characteristic-defining P/T: anything else in a continuous effect
    // (keywords, types, setting base P/T for other cards, conditions) is a different layer or needs
    // state the server does not have yet.
    const PtStatic pt = PtStatic::parse(ability, face.svars);
    const bool cda = pt.kind == PtStatic::Cda;
    // A pure keyword grant (no P/T in the same line) the server evaluates from the board each call.
    const KeywordGrant grant = KeywordGrant::parse(ability, face.svars);
    // A keyword grant may share its line with additive P/T ("gets +1/+1 and has flying"); PtStatic judges that half.
    bool grantOk = grant.supported() && (pt.kind == PtStatic::None ||
                                         (pt.kind == PtStatic::Additive && !pt.defining && pt.reasons.isEmpty()));
    for (const QString &keyword : grant.keywords) {
        if (!isGrantableKeyword(keyword)) {
            grantOk = false;
            if (grant.supported()) {
                reasons.append(QStringLiteral("keyword:") + keyword);
            }
        }
    }
    if (grant.present && !grant.supported()) {
        for (const QString &why : grant.unsupported) {
            if (!why.startsWith(QLatin1String("valid:"))) { // the Affected$ loop below reports those
                reasons.append(why);
            }
        }
    }
    static const QSet<QString> allowed = {"Affected", "AffectedZone", "AddPower", "AddToughness"};
    // The generic AffectedDefined / AddKeyword reasons only stand when nothing more specific explains the refusal:
    // a readable AffectedDefined or a keyword grant that fails for another key is that key's problem.
    const qsizetype reasonsBefore = reasons.size();
    bool genericAffectedDefined = false;
    bool genericAddKeyword = false;
    bool genericAddType = false;
    const TypeGrant typeGrant = TypeGrant::parse(ability);
    static const QSet<QString> cdaKeys = {"CharacteristicDefining", "EffectZone", "SetPower", "SetToughness"};
    for (const auto &[key, value] : ability.params) {
        if (isIgnoredParam(key)) {
            continue;
        }
        if (key == QLatin1String("Affected")) {
            if (pt.defining && value.trimmed() != QLatin1String("Card.Self")) {
                reasons.append(QStringLiteral("cda:param.Affected"));
            }
            for (const QString &part : ValidSelector::parse(value).unsupported) {
                reasons.append(QStringLiteral("valid:") + part);
            }
        } else if (grantOk && (key == QLatin1String("AddKeyword") || key == QLatin1String("AffectedDefined") ||
                               key == QLatin1String("EffectZone"))) {
            continue; // KeywordGrant has checked these
        } else if (key == QLatin1String("AffectedDefined")) {
            // Self, Enchanted, Equipped or AttachedBy Self (PtStatic reads them) on a static that adds to P/T.
            if (pt.kind != PtStatic::Additive || pt.defining) {
                QStringList why;
                continuousAffectedSelector(ability, why);
                reasons.append(why);
                genericAffectedDefined = why.isEmpty();
            }
        } else if (key == QLatin1String("AddType")) {
            // A plain type grant the server reads (grantedTypesOf), alone or beside P/T and keywords.
            if (!typeGrant.present) {
                continue; // a static on another zone: judged by AffectedZone above
            }
            if (!typeGrant.supported() || pt.defining) {
                bool named = false;
                for (const QString &why : typeGrant.unsupported) {
                    if (why.startsWith(QLatin1String("type:")) || why.startsWith(QLatin1String("valid:")) ||
                        why.startsWith(QLatin1String("affected:"))) {
                        reasons.append(why);
                        named = true;
                    }
                }
                genericAddType = !named;
            }
        } else if (key == QLatin1String("Condition") && !pt.defining &&
                   (grantOk || (pt.kind == PtStatic::Additive && pt.condition.isSupported()))) {
            continue; // a named condition the server measures from the board (StaticCondition)
        } else if (key == QLatin1String("AddAbility")) {
            // The server does not run abilities a static grants: name the granted ability's kind.
            const QString name = ability.param(QStringLiteral("AddAbility")).trimmed();
            const ScriptAbility granted = ScriptAbility::parse(face.svars.value(name));
            reasons.append(QStringLiteral("static-param:Continuous.AddAbility") +
                           (granted.isValid() ? QStringLiteral(".") + granted.api : QString()));
        } else if (key == QLatin1String("AddKeyword")) {
            genericAddKeyword = true; // a refused grant: grant.unsupported or the other keys say why
        } else if (key == QLatin1String("AffectedZone")) {
            if (value.trimmed() != QLatin1String("Battlefield")) {
                reasons.append(QStringLiteral("zone:Continuous.AffectedZone.") + value.trimmed());
            }
        } else if (pt.defining && key == QLatin1String("EffectZone")) {
            if (value.trimmed() != QLatin1String("All") && value.trimmed() != QLatin1String("Battlefield")) {
                reasons.append(QStringLiteral("zone:Continuous.EffectZone.") + value.trimmed());
            }
        } else if (pt.defining && (key == QLatin1String("AddPower") || key == QLatin1String("AddToughness"))) {
            reasons.append(QStringLiteral("cda:param.") + key); // a defining static can't also add
        } else if (pt.defining && cdaKeys.contains(key)) {
            continue; // judged below, by whether the amounts parse
        } else if ((key == QLatin1String("CheckSVar") || key == QLatin1String("SVarCompare") ||
                    key == QLatin1String("IsPresent") || key == QLatin1String("PresentCompare") ||
                    key == QLatin1String("PresentZone")) &&
                   !pt.defining && (grantOk || (pt.kind == PtStatic::Additive && pt.condition.isSupported()))) {
            continue; // the server measures this gate from the board (StaticCondition)
        } else if (!allowed.contains(key)) {
            reasons.append(pt.defining ? QStringLiteral("cda:param.") + key
                                       : QStringLiteral("static-param:Continuous.") + key);
        }
    }
    reasons.append(pt.reasons);
    if (reasons.size() == reasonsBefore) {
        if (genericAffectedDefined) {
            reasons.append(QStringLiteral("static-param:Continuous.AffectedDefined"));
        }
        if (genericAddKeyword) {
            reasons.append(QStringLiteral("static-param:Continuous.AddKeyword"));
        }
        if (genericAddType) {
            reasons.append(QStringLiteral("static-param:Continuous.AddType"));
        }
    }
    // A P/T static with no Affected$ can't say which cards it changes, unless it defines its own card.
    if (pt.kind != PtStatic::None && !pt.defining && !ability.has(QStringLiteral("Affected")) &&
        !ability.has(QStringLiteral("AffectedDefined"))) {
        reasons.append(QStringLiteral("static:Continuous.no-Affected"));
    }
    if (cda) {
        // The side a characteristic-defining static leaves alone comes from PT:, which must be a number.
        QString powerSide;
        QString toughnessSide;
        int unused = 0;
        const bool split = splitPT(face.pt, powerSide, toughnessSide);
        if (!pt.setsPower && !(split && parsePTSide(powerSide, unused))) {
            reasons.append(QStringLiteral("cda:no-base.power"));
        }
        if (!pt.setsToughness && !(split && parsePTSide(toughnessSide, unused))) {
            reasons.append(QStringLiteral("cda:no-base.toughness"));
        }
    }
}

/// A trigger the server can offer: an ETB or dies trigger on its own card or a watcher (see TriggerSpec) whose Execute$ chain the resolver
/// supports. Anything else about the trigger is a reason it stays manual.
void checkTrigger(const CardFace &face, const ScriptAbility &trigger, QStringList &reasons, bool remembers = false)
{
    const TriggerSpec spec = TriggerSpec::parse(trigger);
    reasons.append(spec.unsupported);
    // ACTIVATION-LIMIT: isIgnoredParam lets these through for activated abilities. Nothing limits how often a trigger
    // fires, so a trigger carrying one stays manual; only the final-chapter offer judges its own ActivationLimit$.
    const bool chapter =
        spec.event == TriggerSpec::Event::ChapterResolved || spec.event == TriggerSpec::Event::ChapterTriggered;
    for (const QString &key : {QStringLiteral("ActivationLimit"), QStringLiteral("SorcerySpeed")}) {
        const QString reason = QStringLiteral("trigger-param:") + trigger.api + QLatin1Char('.') + key;
        if (trigger.has(key) && !(chapter && key == QLatin1String("ActivationLimit")) && !reasons.contains(reason)) {
            reasons.append(reason);
        }
    }
    // A Phase gate (CheckSVar$) is judged from the board: its SVar and any compare operand must be expressions the
    // evaluator reads. What it can't (a this-turn history count) keeps the trigger manual behind this reason.
    if (spec.event == TriggerSpec::Event::Phase && spec.gate.hasSVarCheck && spec.gate.isSupported() &&
        !spec.gate.unmeasurable(face.svars).isEmpty() && !reasons.contains(QStringLiteral("trigger-param:Phase.CheckSVar"))) {
        reasons.append(QStringLiteral("trigger-param:Phase.CheckSVar"));
    }
    // Modes the server can't run yet are left at their own `trigger:<Mode>` gate; the chain is judged only for the rest.
    const TriggerMode *mode = trigger.isValid() ? TriggerModeRegistry::instance().find(trigger.api) : nullptr;
    if (!mode || !mode->checksChain) {
        return;
    }
    const QString execute = trigger.param(QStringLiteral("Execute")).trimmed();
    if (execute.isEmpty() || !face.svars.contains(execute)) {
        reasons.append(QStringLiteral("svar-missing:") + execute);
        return;
    }
    if (spec.event == TriggerSpec::Event::TapsForMana && spec.staticMana) {
        // A triggered mana ability: the mana path adds its mana at once (manaBonuses), so it is judged there, not as a chain.
        const ScriptAbility effect = ScriptAbility::parse(face.svars.value(execute));
        if (!effect.isValid() || effect.api != QLatin1String("Mana") || effect.kind == QLatin1String("Mode")) {
            reasons.append(QStringLiteral("trigger-mana:effect"));
            return;
        }
        const qsizetype index = &trigger - face.triggers.constData();
        bool found = false;
        if (index >= 0 && index < face.triggers.size()) {
            for (const ManaBonus &bonus : manaBonuses(face)) {
                if (bonus.triggerIndex == index) {
                    found = true;
                    for (const QString &why : bonus.unsupported) {
                        reasons.append(QStringLiteral("trigger-mana:") + why);
                    }
                }
            }
        }
        if (!found) {
            reasons.append(QStringLiteral("trigger-mana:unread"));
        }
        return;
    }
    int targeted = 0;
    bool playerChosen = false;
    ChainFlow flow;
    flow.remembers = remembers; // a delayed trigger carries cards its chain reads as Remembered
    flow.insideSpellCast = spec.event == TriggerSpec::Event::SpellCast;
    checkChain(face, ScriptAbility::parse(face.svars.value(execute)), reasons, targeted, playerChosen, flow, 0,
               triggerScopeForEvent(spec.event));
}

} // namespace

TriggerScope triggerScopeFor(const ScriptAbility &trigger)
{
    return triggerScopeForEvent(TriggerSpec::parse(trigger).event);
}

QStringList checkAbilityLink(const ScriptAbility &withUnless, bool playerChosen, const QMap<QString, QString> *svars,
                             const TriggerScope &triggerScope, bool hasTarget)
{
    QStringList reasons;
    if (!withUnless.isValid()) {
        reasons.append(QStringLiteral("unparsed"));
        return reasons;
    }
    // UnlessCost$ (PROMPT-S6) is a prompt in front of the effect: the effect is judged without it.
    const UnlessSpec unless = UnlessSpec::parse(withUnless);
    if (unless.present && !unless.isSupported()) {
        reasons.append(unless.unsupported);
        return reasons;
    }
    if (unless.present && unless.activator && !triggerScope.hasTriggeredActivator) {
        reasons.append(QStringLiteral("unless:payer:TriggeredActivator"));
        return reasons;
    }
    if (unless.present && unless.payer == UnlessSpec::Payer::Targeted && !withUnless.has(QStringLiteral("ValidTgts"))) {
        // COUNTER-UNLESS: the payer is read from this link's own target; an earlier link's target is not.
        reasons.append(QStringLiteral("unless:payer:TargetedController"));
        return reasons;
    }
    // ALT-S3: `Condition$ Kicked` is a gate the server reads from the spell, not a parameter of the effect.
    const ScriptAbility gated = unless.present ? UnlessSpec::stripped(withUnless) : withUnless;
    const ScriptAbility ability = hasKickedCondition(gated) ? withoutKickedCondition(gated) : gated;
    // DEFINED-MORE: the triggering card exists only where the trigger's event hands one over.
    QStringList triggeredReasons;
    if (takesDefinedCards(ability.api) && ability.has(QStringLiteral("Defined"))) {
        const DefinedSpec named = DefinedSpec::parse(ability.param(QStringLiteral("Defined")));
        if (named.usesTriggered() && !triggerScope.hasTriggeredCard) {
            triggeredReasons.append(QStringLiteral("defined:%1.%2").arg(ability.api, named.form));
        }
    }
    const EffectCheck *registered = EffectRegistry::instance().find(ability.api);
    if (registered && registered->applies && !registered->applies(ability)) {
        registered = nullptr; // the family covers only part of this API; the built-in table has the rest
    }
    if (registered) {
        reasons.append(registered->checkWithSvars ? registered->checkWithSvars(ability, playerChosen, svars)
                                                  : registered->check(ability, playerChosen));
        reasons.append(triggeredReasons);
        return reasons;
    }
    const auto api = supportedApis().constFind(ability.api);
    if (api == supportedApis().constEnd()) {
        reasons.append(QStringLiteral("api:") + ability.api);
    } else {
        checkParams(ability, api.value(), reasons, playerChosen, svars, triggerScope, hasTarget);
        checkTargets(ability, reasons);
        reasons.append(triggeredReasons);
    }
    return reasons;
}

QStringList checkTriggerLine(const CardFace &face, const ScriptAbility &trigger, bool remembers)
{
    QStringList reasons;
    checkTrigger(face, trigger, reasons, remembers);
    return reasons;
}

QStringList checkLinkParams(const ScriptAbility &ability, const QSet<QString> &allowed, bool playerChosen,
                            const QMap<QString, QString> *svars)
{
    QStringList reasons;
    checkParams(ability, allowed, reasons, playerChosen, svars);
    return reasons;
}

QStringList pumpKeywords(const QString &kw, QStringList *unsupported)
{
    static const QSet<QString> simple = {"Flying",     "Trample",   "Deathtouch",    "Lifelink",
                                         "First Strike", "Double Strike", "Vigilance", "Menace",
                                         "Indestructible", "Hexproof", "Reach",       "Haste"};
    QStringList result;
    for (const QString &part : kw.split(QLatin1Char('&'), Qt::SkipEmptyParts)) {
        const QString keyword = part.trimmed();
        if (simple.contains(keyword)) {
            if (!result.contains(keyword)) {
                result.append(keyword);
            }
        } else if (unsupported) {
            unsupported->append(keyword);
        }
    }
    return result;
}

bool changesTypes(const ScriptAbility &ability)
{
    if (!ability.isValid() || ability.api != QLatin1String("Continuous")) {
        return false;
    }
    static const QRegularExpression typeKey(QStringLiteral("^(Add|Remove|Set)[A-Za-z]*Types?$"));
    for (const auto &[key, value] : ability.params) {
        if (typeKey.match(key).hasMatch()) {
            return true;
        }
    }
    return false;
}

ActivationRestriction ActivationRestriction::parse(const ScriptAbility &ability)
{
    ActivationRestriction r;
    if (ability.has(QStringLiteral("SorcerySpeed"))) {
        const QString v = ability.param(QStringLiteral("SorcerySpeed")).trimmed();
        if (v.compare(QLatin1String("True"), Qt::CaseInsensitive) == 0) {
            r.sorcerySpeed = true;
        } else if (v.compare(QLatin1String("False"), Qt::CaseInsensitive) != 0) {
            r.reasons.append(QStringLiteral("param:%1.SorcerySpeed").arg(ability.api));
        }
    }
    if (ability.has(QStringLiteral("ActivationLimit"))) {
        bool ok = false;
        const int n = ability.param(QStringLiteral("ActivationLimit")).trimmed().toInt(&ok);
        if (ok && n >= 1) {
            r.limit = n;
        } else {
            r.reasons.append(QStringLiteral("param:%1.ActivationLimit").arg(ability.api));
        }
    }
    return r;
}

bool isIgnoredParam(const QString &key)
{
    static const QSet<QString> ignored = {"TgtPrompt", "PrecostDesc", "CostDesc", "IsCurse", "DeckHints",
                                                  // PW-LOYALTY: marks a loyalty ability; the loyalty cost and the once-per-turn
                                                  // limit are enforced where the ability is activated and paid
                                                  "Planeswalker", "Ultimate",
                                                  // ACTIVATION-LIMIT: timing restrictions, enforced where the ability is
                                                  // activated (server_abilities.cpp); values judged by ActivationRestriction
                                                  "ActivationLimit", "SorcerySpeed"};
    return key.startsWith(QLatin1String("AI")) || key.endsWith(QLatin1String("Description")) ||
           key.endsWith(QLatin1String("Desc")) ||
           ignored.contains(key);
}

// Reports each `K:` line with the spec parser that covers it. Informational only (KCOV): nothing here
// vetoes a face or changes `supported`.
static void checkKeywords(const CardFace &face, QList<KeywordSupport> &out)
{
    for (int i = 0; i < face.keywords.size(); ++i) {
        const QString &line = face.keywords[i];
        KeywordSupport entry;
        entry.source = QStringLiteral("K:%1").arg(i);
        const qsizetype colon = line.indexOf(QLatin1Char(':'));
        entry.family = (colon > 0 ? line.left(colon) : line).trimmed();
        auto prefixed = [&](const QStringList &reasons) {
            for (const QString &r : reasons) {
                entry.reasons.append(r.startsWith(QLatin1String("keyword:")) ? r
                                                                           : QStringLiteral("keyword:%1.%2").arg(entry.family, r));
            }
        };
        AttachSpec::Enchant enchant;
        AttachSpec::Equip equip;
        const AltCastSpec alt = AltCastSpec::parse(line);
        const EtbCounter etb = EtbCounter::parse(line, face.svars);
        if (AttachSpec::parseEnchant(line, enchant)) {
            entry.recognised = true;
            if (!enchant.isSupported()) {
                entry.reasons.append(QStringLiteral("keyword:Enchant.selector"));
            }
        } else if (AttachSpec::parseEquip(line, equip)) {
            entry.recognised = true;
            if (!equip.cost.isSupported()) {
                entry.reasons.append(QStringLiteral("keyword:Equip.cost"));
            }
            if (!equip.selector.isSupported()) {
                entry.reasons.append(QStringLiteral("keyword:Equip.selector"));
            }
            if (equip.hasReduceCost) {
                entry.reasons.append(QStringLiteral("keyword:Equip.reducecost"));
            }
        } else if (alt.kind != AltCastSpec::None) {
            entry.recognised = true;
            prefixed(alt.reasons);
        } else if (const EtbChooseSpec choose = EtbChooseSpec::parseLine(line, face); choose.present) {
            entry.recognised = true;
            prefixed(choose.unsupported);
        } else if (entry.family == QLatin1String("etbCounter")) {
            entry.recognised = true;
            prefixed(etb.unsupported);
            if (etb.unsupported.isEmpty() && !etb.isValid()) {
                entry.reasons.append(QStringLiteral("keyword:etbCounter.shape"));
            }
        }
        entry.parsed = entry.recognised && entry.reasons.isEmpty();
        out.append(entry);
    }
}

FaceSupport checkSupport(const CardFace &face)
{
    FaceSupport result;

    bool cdaPower = false;
    bool cdaToughness = false;
    for (const ScriptAbility &s : face.statics) {
        checkStatic(face, s, result.vetoReasons);
        const PtStatic pt = PtStatic::parse(s, face.svars);
        if (pt.kind == PtStatic::Cda) {
            if ((pt.setsPower && cdaPower) || (pt.setsToughness && cdaToughness)) {
                result.vetoReasons.append(QStringLiteral("cda:duplicate"));
            }
            cdaPower = cdaPower || pt.setsPower;
            cdaToughness = cdaToughness || pt.setsToughness;
        }
    }
    result.vetoedByStatic = !result.vetoReasons.isEmpty();
    for (const ScriptAbility &r : face.replacements) {
        const ReplacementSpec spec = ReplacementSpec::parse(face, r);
        if (spec.kind == ReplacementSpec::Unsupported) { // applied kinds: Server_Game::applyEnterReplacements
            result.vetoReasons.append(spec.reason());
            result.vetoedByReplacement = true;
        }
    }
    result.vetoed = !result.vetoReasons.isEmpty();

    for (int i = 0; i < face.abilities.size(); ++i) {
        const ScriptAbility &a = face.abilities[i];
        AbilitySupport entry;
        entry.source = QStringLiteral("A:%1").arg(i);
        entry.api = a.api;
        int targeted = 0;
        bool playerChosen = false;
        ChainFlow flow;
        if (a.kind == QLatin1String("AB") &&
            (a.api == QLatin1String("Mana") || a.api == QLatin1String("ManaReflected"))) {
            entry.reasons = manaAbilityReasons(face, i); // the mana path (MANA-S8), not the effect resolver
        } else {
            checkChain(face, a, entry.reasons, targeted, playerChosen, flow);
            entry.reasons.append(ActivationRestriction::parse(a).reasons);
        }
        entry.supported = entry.reasons.isEmpty() && !result.vetoed;
        result.abilities.append(entry);
    }
    // Triggers are offered to their controller as stack tokens and run only when resolved.
    for (int i = 0; i < face.triggers.size(); ++i) {
        AbilitySupport entry;
        entry.source = QStringLiteral("T:%1").arg(i);
        entry.api = face.triggers[i].api;
        checkTrigger(face, face.triggers[i], entry.reasons);
        entry.supported = entry.reasons.isEmpty() && !result.vetoed;
        result.abilities.append(entry);
    }
    checkKeywords(face, result.keywordLines);
    return result;
}

bool FaceSupport::anythingAutomated(const CardFace &face) const
{
    if (vetoed) {
        return false;
    }
    if (!face.statics.isEmpty()) {
        return true;
    }
    for (const AbilitySupport &a : abilities) {
        if (a.supported) {
            return true;
        }
    }
    return false;
}

} // namespace rules
