#include "trigger_attacks.h"

#include "script_support.h"

#include <QRegularExpression>
#include <QSet>

namespace rules
{

bool AttackTargets::accepts(Kind kind, bool controlledByYou) const
{
    if (any) {
        return true;
    }
    if (kind == Kind::Player) {
        return player || (you && controlledByYou) || (opponent && !controlledByYou);
    }
    return planeswalker || (pwYouCtrl && controlledByYou) || (pwOppCtrl && !controlledByYou);
}

namespace
{

/// False when an alternative is not one of the shapes AttackTargets can answer.
bool parseTargets(const QString &text, AttackTargets &out)
{
    out = AttackTargets();
    if (text.trimmed().isEmpty()) {
        return true;
    }
    out.any = false;
    for (const QString &raw : text.split(QLatin1Char(','))) {
        const QString term = raw.trimmed();
        if (term == QLatin1String("You")) {
            out.you = true;
        } else if (term == QLatin1String("Opponent") || term == QLatin1String("Player.Opponent")) {
            out.opponent = true;
        } else if (term == QLatin1String("Player")) {
            out.player = true;
        } else if (term == QLatin1String("Planeswalker")) {
            out.planeswalker = true;
        } else if (term == QLatin1String("Planeswalker.YouCtrl")) {
            out.pwYouCtrl = true;
        } else if (term == QLatin1String("Planeswalker.OppCtrl")) {
            out.pwOppCtrl = true;
        } else {
            return false;
        }
    }
    return true;
}

} // namespace

AttacksSpec AttacksSpec::parse(const ScriptAbility &trigger)
{
    AttacksSpec spec;
    spec.declaredBatch = trigger.api == QLatin1String("AttackersDeclared") || trigger.api == QLatin1String("AttackersDeclaredOneTarget");
    const QString mode = trigger.api;
    const QString prefix = QStringLiteral("trigger-param:") + mode + QLatin1Char('.');
    const QString validKey = spec.declaredBatch ? QStringLiteral("ValidAttackers") : QStringLiteral("ValidCard");
    const QString targetKey = spec.declaredBatch ? QStringLiteral("AttackedTarget") : QStringLiteral("Attacked");

    static const QSet<QString> common = {"Execute", "OptionalDecider", "TriggerZones", "Alone"};
    for (const auto &param : trigger.params) {
        const QString &key = param.first;
        if (isIgnoredParam(key) || key == QLatin1String("Secondary") || key == QLatin1String("Mode") ||
            common.contains(key) || key == validKey || key == targetKey ||
            (spec.declaredBatch && key == QLatin1String("AttackingPlayer"))) {
            continue;
        }
        spec.unsupported.append(prefix + key);
    }

    QString valid = trigger.param(validKey).trimmed();
    if (valid.isEmpty() && spec.declaredBatch) {
        valid = QStringLiteral("Card"); // no ValidAttackers: any declared attacker
    }
    spec.selfOnly = valid == QLatin1String("Card.Self");
    spec.attackers = ValidSelector::parse(valid);
    // The attachment props are about the source of an effect, not the attacker, so they mean nothing here.
    static const QRegularExpression attachment(QStringLiteral("EquippedBy|EnchantedBy|AttachedBy"));
    if (valid.isEmpty() || !spec.attackers.isSupported() || attachment.match(valid).hasMatch()) {
        spec.unsupported.append(QStringLiteral("trigger-valid:") + (valid.isEmpty() ? QStringLiteral("(none)") : valid));
    }

    if (!parseTargets(trigger.param(targetKey), spec.attacked)) {
        spec.unsupported.append(prefix + targetKey);
    }
    if (spec.declaredBatch) {
        const QString who = trigger.param(QStringLiteral("AttackingPlayer")).trimmed();
        if (who.isEmpty() || who == QLatin1String("Player")) {
            spec.attackingPlayer = Who::Any;
        } else if (who == QLatin1String("You")) {
            spec.attackingPlayer = Who::You;
        } else if (who == QLatin1String("Opponent") || who == QLatin1String("Player.Opponent")) {
            spec.attackingPlayer = Who::Opponent;
        } else {
            spec.unsupported.append(prefix + QStringLiteral("AttackingPlayer"));
        }
    }
    if (trigger.has(QStringLiteral("Alone"))) {
        if (trigger.param(QStringLiteral("Alone")).trimmed() == QLatin1String("True")) {
            spec.alone = true;
        } else {
            spec.unsupported.append(prefix + QStringLiteral("Alone"));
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

} // namespace rules
