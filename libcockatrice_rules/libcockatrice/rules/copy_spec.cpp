#include "copy_spec.h"

#include "script_support.h"

#include <QRegularExpression>
#include <QSet>

namespace rules
{

namespace
{
const QString kTrue = QStringLiteral("True");

QString apiName(CopySpec::Api api)
{
    switch (api) {
        case CopySpec::Api::CopyPermanent:
            return QStringLiteral("CopyPermanent");
        case CopySpec::Api::Clone:
            return QStringLiteral("Clone");
        case CopySpec::Api::CopySpellAbility:
            return QStringLiteral("CopySpellAbility");
    }
    return {};
}

/// Parameters that belong to the ability as a whole (cost, speed, chaining, loyalty), handled by the caller
/// of the spec and not by the copy itself.
bool isAbilityLevel(const QString &key)
{
    static const QSet<QString> keys = {"Cost",       "SubAbility",  "SorcerySpeed", "ActivationLimit",
                                       "Planeswalker", "Ultimate", "Secondary"};
    return keys.contains(key);
}

bool parseInt(const QString &text, int &value)
{
    bool ok = false;
    const int v = text.trimmed().toInt(&ok);
    if (ok) {
        value = v;
    }
    return ok;
}

QStringList splitAmp(const QString &text)
{
    QStringList out;
    for (const QString &part : text.split(QLatin1Char('&'), Qt::SkipEmptyParts)) {
        out.append(part.trimmed());
    }
    return out;
}

struct Parser
{
    CopySpec &spec;
    const QMap<QString, QString> &svars;
    const QString api;

    void refuse(const QString &reason)
    {
        if (!spec.unsupported.contains(reason)) {
            spec.unsupported.append(reason);
        }
    }

    bool allowed(const QString &key) const
    {
        static const QSet<QString> common = {"Defined", "ValidTgts", "TargetMin", "TargetMax", "Optional"};
        static const QSet<QString> permanent = {"NumCopies",   "TokenTapped", "TokenAttacking",
                                                "PumpKeywords", "AddTypes",    "SetPower",
                                                "SetToughness", "PumpDuration"};
        static const QSet<QString> clone = {"Choices",  "CloneTarget", "Duration", "AddTypes",
                                            "SetPower", "SetToughness"};
        static const QSet<QString> spell = {"Amount", "MayChooseTarget", "TargetType"};
        if (common.contains(key)) {
            return true;
        }
        switch (spec.api) {
            case CopySpec::Api::CopyPermanent:
                return permanent.contains(key);
            case CopySpec::Api::Clone:
                return clone.contains(key);
            case CopySpec::Api::CopySpellAbility:
                return spell.contains(key);
        }
        return false;
    }

    void boolFlag(const QString &key, const QString &value, bool &flag)
    {
        if (value == kTrue) {
            flag = true;
        } else if (value != QLatin1String("False")) {
            refuse(QStringLiteral("value:%1.%2").arg(api, key));
        }
    }

    void defined(const QString &value)
    {
        spec.defined = value;
        static const QSet<QString> permanent = {"Self", "Targeted", "TriggeredCard", "TriggeredCardLKICopy"};
        static const QSet<QString> spell = {"TriggeredSpellAbility", "Targeted"};
        const bool ok = spec.api == CopySpec::Api::CopySpellAbility ? spell.contains(value) : permanent.contains(value);
        if (!ok) {
            refuse(QStringLiteral("defined:%1.%2").arg(api, value));
        }
    }

    void count(const QString &key, const QString &value)
    {
        spec.numCopiesText = value;
        int n = 0;
        if (parseInt(value, n)) {
            if (n < 1) {
                refuse(QStringLiteral("expr:%1.%2").arg(api, key));
            }
            spec.numCopies = n;
            return;
        }
        static const QRegularExpression name(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
        const bool isExpr = value.startsWith(QLatin1String("Count$")) || value.startsWith(QLatin1String("Number$")) ||
                            value.startsWith(QLatin1String("SVar$"));
        if (!isExpr && !name.match(value).hasMatch()) {
            refuse(QStringLiteral("expr:%1.%2").arg(api, key));
            return;
        }
        spec.numCopiesIsExpr = true;
        spec.numCopiesExpr = CountExpr::parse(isExpr ? value : QStringLiteral("SVar$") + value, svars);
        if (!spec.numCopiesExpr.isSupported()) {
            refuse(QStringLiteral("expr:%1.%2").arg(api, key));
        }
    }

    void duration(const QString &value)
    {
        spec.durationText = value;
        if (value == QLatin1String("Permanent")) {
            spec.duration = CopySpec::Duration::Permanent;
        } else if (value == QLatin1String("UntilEndOfTurn") || value == QLatin1String("EOT")) {
            spec.duration = CopySpec::Duration::EndOfTurn;
        } else {
            spec.duration = CopySpec::Duration::Other;
            refuse(QStringLiteral("duration:") + value);
        }
    }

    void power(const QString &key, const QString &value, bool &sets, int &out)
    {
        sets = parseInt(value, out);
        if (!sets) {
            refuse(QStringLiteral("expr:%1.%2").arg(api, key));
        }
    }

    void validOf(const QString &text, ValidSelector &out)
    {
        out = ValidSelector::parse(text);
        for (const QString &part : out.unsupported) {
            refuse(QStringLiteral("valid:") + part);
        }
    }

    void cloneTarget(const QString &value)
    {
        spec.cloneTarget = value;
        static const QSet<QString> known = {"Self", "ParentTarget", "ReplacedCard"};
        if (!known.contains(value)) {
            refuse(QStringLiteral("clonetarget:") + value.section(QLatin1Char(' '), 0, 0));
        }
    }

    void targetType(const QString &value)
    {
        spec.targetType = value;
        static const QSet<QString> bases = {"Spell", "Activated", "Triggered"};
        for (const QString &part : value.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QStringList pieces = part.trimmed().split(QLatin1Char('.'));
            if (!bases.contains(pieces.first()) || pieces.size() > 2 ||
                (pieces.size() == 2 && pieces.at(1) != QLatin1String("YouCtrl"))) {
                refuse(QStringLiteral("targettype:") + part.trimmed());
            }
        }
    }

    void targets()
    {
        if ((spec.targetMax > 1) || spec.targetMin > 1) {
            refuse(QStringLiteral("targets:many"));
        }
    }

    void one(const QString &key, const QString &value)
    {
        if (key == QLatin1String("Defined")) {
            defined(value);
        } else if (key == QLatin1String("ValidTgts")) {
            spec.validTgts = value;
            validOf(value, spec.tgts);
        } else if (key == QLatin1String("TargetMin") || key == QLatin1String("TargetMax")) {
            int n = 0;
            if (!parseInt(value, n)) {
                refuse(QStringLiteral("expr:") + key);
            } else {
                (key == QLatin1String("TargetMin") ? spec.targetMin : spec.targetMax) = n;
            }
        } else if (key == QLatin1String("Optional")) {
            boolFlag(key, value, spec.optional);
        } else if (key == QLatin1String("NumCopies") || key == QLatin1String("Amount")) {
            count(key, value);
        } else if (key == QLatin1String("TokenTapped")) {
            boolFlag(key, value, spec.tapped);
        } else if (key == QLatin1String("TokenAttacking")) {
            boolFlag(key, value, spec.attacking);
        } else if (key == QLatin1String("PumpKeywords")) {
            QStringList bad;
            spec.pumpKeywords = pumpKeywords(value, &bad);
            if (!bad.isEmpty()) {
                refuse(QStringLiteral("keyword:") + bad.first());
            }
        } else if (key == QLatin1String("AddTypes")) {
            static const QRegularExpression word(QStringLiteral("^[A-Za-z]+( [A-Za-z]+)?$"));
            spec.addTypes = splitAmp(value);
            for (const QString &t : spec.addTypes) {
                if (!word.match(t).hasMatch()) {
                    refuse(QStringLiteral("value:%1.AddTypes").arg(api));
                    break;
                }
            }
        } else if (key == QLatin1String("SetPower")) {
            power(key, value, spec.setsPower, spec.setPower);
        } else if (key == QLatin1String("SetToughness")) {
            power(key, value, spec.setsToughness, spec.setToughness);
        } else if (key == QLatin1String("Duration") || key == QLatin1String("PumpDuration")) {
            duration(value);
        } else if (key == QLatin1String("MayChooseTarget")) {
            boolFlag(key, value, spec.mayChooseTarget);
        } else if (key == QLatin1String("TargetType")) {
            targetType(value);
        } else if (key == QLatin1String("Choices")) {
            spec.choices = value;
            validOf(value, spec.choicesSelector);
        } else if (key == QLatin1String("CloneTarget")) {
            cloneTarget(value);
        }
    }
};
} // namespace

bool CopySpec::isCopyApi(const QString &api)
{
    return api == QLatin1String("CopyPermanent") || api == QLatin1String("Clone") ||
           api == QLatin1String("CopySpellAbility");
}

bool CopySpec::parse(const ScriptAbility &line, const QMap<QString, QString> &svars, CopySpec &out)
{
    if (!line.isValid() || !isCopyApi(line.api) ||
        (line.kind != QLatin1String("SP") && line.kind != QLatin1String("AB") && line.kind != QLatin1String("DB"))) {
        return false;
    }
    out = CopySpec();
    out.kind = line.kind;
    out.api = line.api == QLatin1String("Clone") ? Api::Clone
              : line.api == QLatin1String("CopySpellAbility") ? Api::CopySpellAbility
                                                              : Api::CopyPermanent;
    Parser p{out, svars, apiName(out.api)};
    for (const auto &[key, rawValue] : line.params) {
        const QString value = rawValue.trimmed();
        if (isIgnoredParam(key) || isAbilityLevel(key)) {
            continue;
        }
        if (!p.allowed(key)) {
            p.refuse(QStringLiteral("param:%1.%2").arg(p.api, key));
            continue;
        }
        p.one(key, value);
    }
    p.targets();
    // Something must say what is copied. Clone may name it with Choices$, CopySpellAbility only with Defined$ or a target.
    if (out.defined.isEmpty() && out.validTgts.isEmpty() && out.choices.isEmpty()) {
        p.refuse(QStringLiteral("source:%1").arg(p.api));
    }
    return true;
}

QList<CopySpec> CopySpec::parseFace(const CardFace &face)
{
    QList<CopySpec> specs;
    CopySpec spec;
    for (const ScriptAbility &line : face.abilities) {
        if (parse(line, face.svars, spec)) {
            specs.append(spec);
        }
    }
    for (auto it = face.svars.cbegin(); it != face.svars.cend(); ++it) {
        if (parse(ScriptAbility::parse(it.value()), face.svars, spec)) {
            specs.append(spec);
        }
    }
    return specs;
}

} // namespace rules
