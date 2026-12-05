#include "alt_cast_spec.h"

namespace rules
{

namespace
{

/// Parses one cost field and records why it can't be used. False when the cost is unusable.
bool takeCost(const QString &text, Cost &out, QStringList &reasons)
{
    out = Cost::parse(text.trimmed());
    bool ok = true;
    if (out.empty) {
        reasons.append(QStringLiteral("cost:empty"));
        ok = false;
    }
    if (!out.mana.valid) {
        reasons.append(QStringLiteral("cost:mana"));
        ok = false;
    }
    for (const QString &token : out.unknownTokens) {
        reasons.append(QStringLiteral("cost:unknown:") + token);
        ok = false;
    }
    return ok;
}

} // namespace

AltCastSpec AltCastSpec::parse(const QString &keyword)
{
    AltCastSpec spec;
    const QStringList fields = keyword.split(QLatin1Char(':'));
    const QString &name = fields.first();
    int firstCost = 1;
    int maxFields = 2;
    if (name == QLatin1String("Cycling")) {
        spec.kind = Cycling;
    } else if (name == QLatin1String("TypeCycling")) {
        spec.kind = TypeCycling;
        firstCost = 2;
        maxFields = 4;
    } else if (name == QLatin1String("Flashback")) {
        spec.kind = Flashback;
    } else if (name == QLatin1String("Unearth")) {
        spec.kind = Unearth;
    } else if (name == QLatin1String("Escape")) {
        spec.kind = Escape;
    } else if (name == QLatin1String("Kicker")) {
        spec.kind = Kicker;
        maxFields = 3;
    } else if (name == QLatin1String("Multikicker")) {
        spec.kind = Multikicker;
    } else if (name == QLatin1String("Buyback")) {
        spec.kind = Buyback;
    } else {
        return spec;
    }

    if (spec.kind == TypeCycling) {
        spec.cardType = fields.value(1).trimmed();
        if (spec.cardType.isEmpty()) {
            spec.reasons.append(QStringLiteral("field:type"));
        }
    }
    if (fields.size() <= firstCost) {
        spec.reasons.append(QStringLiteral("field:cost"));
        return spec;
    }
    takeCost(fields.at(firstCost), spec.cost, spec.reasons);

    if (spec.kind == TypeCycling && fields.size() == 4) {
        spec.description = fields.at(3);
    } else if (spec.kind == Kicker && fields.size() == 3) {
        spec.hasSecondCost = true;
        takeCost(fields.at(2), spec.secondCost, spec.reasons);
    } else if (fields.size() > maxFields) {
        spec.reasons.append(QStringLiteral("field:extra"));
    }

    if (spec.kind == Escape) {
        bool found = false;
        QList<CostPart> rest;
        for (const CostPart &part : spec.cost.parts) {
            if (part.kind == QLatin1String("ExileFromGrave") && !found) {
                found = true;
                spec.exileCount = part.amount;
                spec.exileSelector = part.selector;
                if (part.amountIsX || part.amount <= 0) {
                    spec.reasons.append(QStringLiteral("escape:exileAmount"));
                }
            } else {
                rest.append(part);
            }
        }
        if (!found) {
            spec.reasons.append(QStringLiteral("escape:noexile"));
        }
        spec.cost.parts = rest;
    }
    return spec;
}

AltCastSpec AltCastSpec::firstSupported(const CardFace &face, Kind wanted)
{
    for (const QString &line : face.keywords) {
        const AltCastSpec spec = parse(line);
        if (spec.kind == wanted && spec.isSupported()) {
            return spec;
        }
    }
    return AltCastSpec();
}

ScriptAbility AltCastSpec::typeCyclingLink() const
{
    const QString type = cardType == QLatin1String("Basic") ? QStringLiteral("Land.Basic") : cardType;
    return ScriptAbility::parse(QStringLiteral("DB$ ChangeZone | Origin$ Library | Destination$ Hand | ChangeType$ %1 | "
                                               "ChangeNum$ 1 | Reveal$ True")
                                    .arg(type));
}

bool hasKickedCondition(const ScriptAbility &link)
{
    return link.isValid() && link.param(QStringLiteral("Condition")).trimmed() == QLatin1String("Kicked");
}

ScriptAbility withoutKickedCondition(const ScriptAbility &link)
{
    ScriptAbility result = link;
    result.params.clear();
    for (const auto &pair : link.params) {
        if (pair.first != QLatin1String("Condition")) {
            result.params.append(pair);
        }
    }
    return result;
}

} // namespace rules
