#include "attach_spec.h"

#include <QRegularExpression>

namespace rules
{

namespace
{
bool isTrue(const ScriptAbility &a, const char *key)
{
    return a.param(QString::fromLatin1(key)).trimmed().compare(QLatin1String("True"), Qt::CaseInsensitive) == 0;
}

int intParam(const ScriptAbility &a, const char *key, int fallback)
{
    bool ok = false;
    const int v = a.param(QString::fromLatin1(key)).trimmed().toInt(&ok);
    return ok ? v : fallback;
}
} // namespace

bool AttachSpec::parseEnchant(const QString &keyword, Enchant &out)
{
    const QStringList f = keyword.split(QLatin1Char(':'));
    if (f.size() < 2 || f.first() != QLatin1String("Enchant") || f.at(1).trimmed().isEmpty()) {
        return false;
    }
    out = Enchant();
    out.valid = f.at(1).trimmed();
    out.description = f.size() > 2 ? f.mid(2).join(QLatin1Char(':')).trimmed() : QString();
    if (out.valid == QLatin1String("Player") || out.valid == QLatin1String("Opponent")) {
        out.playerTarget = true;
        out.opponentOnly = out.valid == QLatin1String("Opponent");
    } else {
        out.selector = ValidSelector::parse(out.valid);
    }
    return true;
}

bool AttachSpec::parseEquip(const QString &keyword, Equip &out)
{
    const QStringList f = keyword.split(QLatin1Char(':'));
    if (f.size() < 2 || f.first() != QLatin1String("Equip") || f.at(1).trimmed().isEmpty()) {
        return false;
    }
    out = Equip();
    out.costText = f.at(1).trimmed();
    out.cost = Cost::parse(out.costText);
    out.valid = f.value(2).trimmed();
    out.description = f.value(3).trimmed();
    if (!out.valid.isEmpty()) {
        out.selector = ValidSelector::parse(out.valid);
    }
    // `Equip:<cost>:<valid>:<desc>:<extras>[:reminder[:flavour]]`; extras is `Key$ Value | Key$ Value`.
    out.extras = f.value(4).trimmed();
    out.trailing = f.mid(qMin(5, f.size()));
    for (QString &t : out.trailing) {
        t = t.trimmed();
    }
    for (const QString &pair : out.extras.split(QStringLiteral(" | "), Qt::SkipEmptyParts)) {
        const int dollar = pair.indexOf(QLatin1Char('$'));
        if (dollar < 0) {
            continue;
        }
        const QString key = pair.left(dollar).trimmed();
        const QString value = pair.mid(dollar + 1).trimmed();
        if (key == QLatin1String("ActivationLimit")) {
            out.activationLimit = value.toInt();
        } else if (key == QLatin1String("ReduceCost") || key == QLatin1String("RaiseCost")) {
            out.hasReduceCost = true;
        }
    }
    return true;
}

bool AttachSpec::parseAbility(const CardFace *face, const ScriptAbility &line, Ability &out)
{
    if (!line.isValid() || line.api != QLatin1String("Attach")) {
        return false;
    }
    out = Ability();
    out.kind = line.kind;
    if (line.kind == QLatin1String("AB")) {
        out.cost = Cost::parse(line.param(QStringLiteral("Cost")));
    } else if (line.kind == QLatin1String("SP") && face) {
        out.cost = Cost::forSpell(*face, line);
    }
    out.validTgts = line.param(QStringLiteral("ValidTgts")).trimmed();
    if (!out.validTgts.isEmpty()) {
        out.tgts = ValidSelector::parse(out.validTgts);
    }
    out.targetMin = intParam(line, "TargetMin", -1);
    out.targetMax = intParam(line, "TargetMax", -1);
    out.object = line.param(QStringLiteral("Object")).trimmed();
    out.defined = line.param(QStringLiteral("Defined")).trimmed();
    out.choices = line.param(QStringLiteral("Choices")).trimmed();
    out.move = isTrue(line, "Move");
    out.optional = isTrue(line, "Optional");
    out.sorcerySpeed = isTrue(line, "SorcerySpeed");
    out.activationLimit = intParam(line, "ActivationLimit", 0);
    out.isCurse = isTrue(line, "IsCurse");
    return true;
}

AttachSpec AttachSpec::parse(const CardFace &face)
{
    AttachSpec spec;
    for (const QString &keyword : face.keywords) {
        Enchant enchant;
        Equip equip;
        if (parseEnchant(keyword, enchant)) {
            spec.enchants.append(enchant);
        } else if (parseEquip(keyword, equip)) {
            spec.equips.append(equip);
        }
    }
    for (const ScriptAbility &line : face.abilities) {
        Ability ability;
        if (parseAbility(&face, line, ability)) {
            spec.abilities.append(ability);
        }
    }
    return spec;
}

bool AttachSpec::isSupported() const
{
    for (const Enchant &e : enchants) {
        if (!e.isSupported()) {
            return false;
        }
    }
    for (const Equip &e : equips) {
        if (!e.isSupported()) {
            return false;
        }
    }
    for (const Ability &a : abilities) {
        if (!a.isSimple()) {
            return false;
        }
    }
    return true;
}

} // namespace rules
