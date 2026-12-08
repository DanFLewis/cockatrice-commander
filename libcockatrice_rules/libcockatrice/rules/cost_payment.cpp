#include "cost_payment.h"

#include <QMap>
#include <climits>

namespace rules
{

namespace
{

const char kTypeLetters[] = "WUBRGC";

/// One way to read a cost's mana shards once every choice (hybrid side, twobrid, Phyrexian life) is made.
struct Alt
{
    ManaPool fixed;  ///< mana of an exact type
    int generic = 0; ///< mana of any type
    int life = 0;    ///< life paid for Phyrexian shards read as life

    [[nodiscard]] int manaCount() const
    {
        return fixed.total() + generic;
    }
    bool operator==(const Alt &o) const
    {
        return fixed == o.fixed && generic == o.generic && life == o.life;
    }
};

/// The mana a cost asks for: every distinct reading of its shards.
struct ManaNeeds
{
    QList<Alt> alts{Alt()};
    bool valid = true; ///< false when a shard names a type outside `WUBRGC`
    bool snow = false; ///< the cost has `{S}`: any mana pays it here (the pool does not know its source)

    /// Folds one shard's options in: every reading so far crossed with every option.
    void apply(const QList<Alt> &options)
    {
        QList<Alt> next;
        for (const Alt &base : std::as_const(alts)) {
            for (const Alt &opt : options) {
                Alt a = base;
                for (int i = 0; i < ManaPool::TypeCount; ++i) {
                    a.fixed.at(i) += opt.fixed.at(i);
                }
                a.generic += opt.generic;
                a.life += opt.life;
                if (!next.contains(a)) {
                    next.append(a);
                }
            }
        }
        alts = next;
    }
};

QList<Alt> colorOptions(const QString &colors, bool &valid)
{
    QList<Alt> options;
    for (const QChar c : colors) {
        const int i = ManaPool::indexOf(c);
        if (i < 0) {
            valid = false;
            continue;
        }
        Alt a;
        a.fixed.at(i) = 1;
        options.append(a);
    }
    return options;
}

ManaNeeds needsOf(const ManaCost &mana)
{
    ManaNeeds needs;
    for (const ManaShard &s : mana.shards) {
        switch (s.kind) {
            case ManaShard::Generic: {
                Alt a;
                a.generic = s.generic;
                needs.apply({a});
                break;
            }
            case ManaShard::Colored:
            case ManaShard::Colorless: {
                const QList<Alt> options = colorOptions(s.colors.left(1), needs.valid);
                if (options.isEmpty()) {
                    needs.valid = false;
                } else {
                    needs.apply(options);
                }
                break;
            }
            case ManaShard::Hybrid: {
                // `WU`, `CW`: one mana of either type (a shard of more than two types is not a printed one)
                QList<Alt> options = colorOptions(s.colors, needs.valid);
                if (s.colors.size() != 2 || options.isEmpty()) {
                    needs.valid = false;
                } else {
                    needs.apply(options);
                }
                break;
            }
            case ManaShard::TwoBrid: {
                // `2W`: two mana of any type, or one of the colour
                QList<Alt> options = colorOptions(s.colors, needs.valid);
                Alt two;
                two.generic = s.generic;
                options.append(two);
                needs.apply(options);
                break;
            }
            case ManaShard::Phyrexian: {
                // `WP`, `WUP`: one mana of the colour (either colour), or 2 life
                QList<Alt> options = colorOptions(s.colors, needs.valid);
                Alt life;
                life.life = 2;
                options.append(life);
                needs.apply(options);
                break;
            }
            case ManaShard::Snow: {
                Alt a;
                a.generic = 1;
                needs.snow = true;
                needs.apply({a});
                break;
            }
            default:
                needs.valid = false; // X: Unsupported before we get here
                break;
        }
    }
    return needs;
}

/// Why v1 can't pay @p cost: `Cost::unsupportedReasons()`, plus `cost:no-cost` and `cost:unknown` for
/// `no cost` and mana that did not parse.
QStringList unsupportedOf(const Cost &cost)
{
    if (cost.mana.noCost) {
        return {QStringLiteral("cost:no-cost")};
    }
    QStringList reasons = cost.unsupportedReasons();
    // needsOf() is only trusted once the shard kinds are all v1 ones (X already has a reason).
    if (reasons.isEmpty() && (!cost.mana.valid || !needsOf(cost.mana).valid)) {
        reasons.append(QStringLiteral("cost:unknown"));
    }
    return reasons;
}

int lifeOf(const Cost &cost)
{
    int life = 0;
    for (const CostPart &p : cost.parts) {
        if (p.kind == QLatin1String("PayLife") && !p.amountIsX) {
            life += p.amount;
        }
    }
    return life;
}

ManaPool nonNegative(const ManaPool &pool)
{
    ManaPool p = pool;
    for (int i = 0; i < ManaPool::TypeCount; ++i) {
        p.at(i) = qMax(0, p.at(i));
    }
    return p;
}

} // namespace

QChar ManaPool::letter(int index)
{
    return index >= 0 && index < TypeCount ? QLatin1Char(kTypeLetters[index]) : QChar();
}

int ManaPool::indexOf(QChar letter)
{
    for (int i = 0; i < TypeCount; ++i) {
        if (letter == QLatin1Char(kTypeLetters[i])) {
            return i;
        }
    }
    return -1;
}

int ManaPool::at(int index) const
{
    switch (index) {
        case 0:
            return w;
        case 1:
            return u;
        case 2:
            return b;
        case 3:
            return r;
        case 4:
            return g;
        default:
            return c;
    }
}

int &ManaPool::at(int index)
{
    switch (index) {
        case 0:
            return w;
        case 1:
            return u;
        case 2:
            return b;
        case 3:
            return r;
        case 4:
            return g;
        default:
            return c;
    }
}

QString ManaPool::toString() const
{
    QStringList parts;
    for (int i = 0; i < TypeCount; ++i) {
        if (at(i) != 0) {
            parts.append(QString::number(at(i)) + letter(i));
        }
    }
    return parts.isEmpty() ? QStringLiteral("0") : parts.join(QLatin1Char(' '));
}

bool ManaPool::operator==(const ManaPool &other) const
{
    return w == other.w && u == other.u && b == other.b && r == other.r && g == other.g && c == other.c;
}

PaymentPlan planPayment(const Cost &cost, const ManaPool &pool, int commanderTax, const QList<CostModifier> &modifiers)
{
    PaymentPlan plan;
    Cost effective = cost;
    if (commanderTax > 0 && !effective.mana.noCost) {
        ManaShard tax;
        tax.kind = ManaShard::Generic;
        tax.generic = commanderTax;
        tax.text = QString::number(commanderTax);
        effective.mana.shards.append(tax);
        effective.empty = false;
    }
    if (!modifiers.isEmpty()) {
        effective = applyCostModifiers(effective, modifiers);
    }
    plan.effectiveCost = effective;
    plan.needsTap = effective.tap;

    plan.reasons = unsupportedOf(effective);
    if (!plan.reasons.isEmpty()) {
        plan.status = PaymentPlan::Unsupported;
        return plan;
    }
    plan.payment.life = lifeOf(effective);

    const ManaNeeds needs = needsOf(effective.mana);
    if (needs.snow) {
        plan.notes.append(QStringLiteral("{S} must be paid with mana from a snow source; the server does not track "
                                         "where mana came from, so pay it from one"));
    }
    const int baseLife = plan.payment.life;
    const ManaPool available = nonNegative(pool);
    QList<PaymentChoice> spends;
    bool ambiguous = false;
    int bestShortfall = INT_MAX;
    QStringList bestReasons;
    for (const Alt &alt : needs.alts) {
        const ManaPool &fixed = alt.fixed;
        ManaPool rest;
        int shortfall = 0;
        QStringList missing;
        for (int i = 0; i < ManaPool::TypeCount; ++i) {
            const int deficit = fixed.at(i) - available.at(i);
            if (deficit > 0) {
                shortfall += deficit;
                missing.append(QStringLiteral("short:") + ManaPool::letter(i));
            }
            rest.at(i) = qMax(0, available.at(i) - fixed.at(i));
        }
        if (alt.generic > rest.total()) {
            shortfall += alt.generic - rest.total();
            missing.append(QStringLiteral("short:generic"));
        }
        if (shortfall > 0) {
            if (shortfall < bestShortfall) {
                bestShortfall = shortfall;
                bestReasons = missing;
            }
            continue;
        }
        PaymentChoice choice;
        choice.spend = fixed;
        choice.life = baseLife + alt.life;
        if (alt.generic > 0) {
            int typesLeft = 0;
            int onlyType = -1;
            for (int i = 0; i < ManaPool::TypeCount; ++i) {
                if (rest.at(i) > 0) {
                    ++typesLeft;
                    onlyType = i;
                }
            }
            if (rest.total() == alt.generic) {
                for (int i = 0; i < ManaPool::TypeCount; ++i) {
                    choice.spend.at(i) += rest.at(i);
                }
            } else if (typesLeft == 1) {
                choice.spend.at(onlyType) += alt.generic;
            } else {
                ambiguous = true;
                continue;
            }
        }
        bool known = false;
        for (const PaymentChoice &c : std::as_const(spends)) {
            known = known || (c.spend == choice.spend && c.life == choice.life);
        }
        if (!known) {
            spends.append(choice);
        }
    }

    if (spends.isEmpty() && !ambiguous) {
        plan.status = PaymentPlan::Insufficient;
        plan.shortfall = bestShortfall;
        plan.reasons = bestReasons;
    } else if (!ambiguous && spends.size() == 1 && spends.first().life == baseLife) {
        // Paying life for a Phyrexian shard is never done for the caster: even the only payable way is theirs to pick.
        plan.status = PaymentPlan::Forced;
        plan.payment = spends.first();
    } else {
        plan.status = PaymentPlan::NeedsChoice;
    }
    return plan;
}

QString checkPayment(const Cost &effectiveCost, const ManaPool &pool, const PaymentChoice &chosen)
{
    const QStringList unsupported = unsupportedOf(effectiveCost);
    if (!unsupported.isEmpty()) {
        return QStringLiteral("cost is not payable automatically (%1)").arg(unsupported.join(QStringLiteral(", ")));
    }
    for (int i = 0; i < ManaPool::TypeCount; ++i) {
        if (chosen.spend.at(i) < 0) {
            return QStringLiteral("negative %1 mana").arg(ManaPool::letter(i));
        }
        if (chosen.spend.at(i) > qMax(0, pool.at(i))) {
            return QStringLiteral("not in pool: pays %1 %2, pool has %3")
                .arg(chosen.spend.at(i))
                .arg(ManaPool::letter(i))
                .arg(qMax(0, pool.at(i)));
        }
    }
    if (chosen.life < 0) {
        return QStringLiteral("negative life payment");
    }

    const ManaNeeds needs = needsOf(effectiveCost.mana);
    const int paid = chosen.spend.total();
    // The readings that take exactly the mana paid; if none does, report against the nearest.
    QList<Alt> sameCount;
    int nearest = -1;
    for (const Alt &alt : needs.alts) {
        if (alt.manaCount() == paid) {
            sameCount.append(alt);
        } else if (nearest < 0 || qAbs(alt.manaCount() - paid) < qAbs(nearest - paid)) {
            nearest = alt.manaCount();
        }
    }
    if (sameCount.isEmpty()) {
        if (paid > nearest) {
            return QStringLiteral("overpaid: pays %1 mana, cost is %2").arg(paid).arg(nearest);
        }
        return QStringLiteral("underpaid: pays %1 mana, cost is %2").arg(paid).arg(nearest);
    }

    // The total matches, so the colours fit when some reading has every fixed type covered; the rest then pays
    // the generic part exactly.
    int bestMissing = INT_MAX;
    QStringList bestTypes;
    QList<Alt> fitting;
    for (const Alt &alt : sameCount) {
        int missing = 0;
        QStringList types;
        for (int i = 0; i < ManaPool::TypeCount; ++i) {
            const int deficit = alt.fixed.at(i) - chosen.spend.at(i);
            if (deficit > 0) {
                missing += deficit;
                types.append(QString::number(deficit) + ManaPool::letter(i));
            }
        }
        if (missing == 0) {
            fitting.append(alt);
        } else if (missing < bestMissing) {
            bestMissing = missing;
            bestTypes = types;
        }
    }
    if (fitting.isEmpty()) {
        return QStringLiteral("wrong colour: needs %1 more").arg(bestTypes.join(QLatin1Char(' ')));
    }

    const int life = lifeOf(effectiveCost);
    for (const Alt &alt : fitting) {
        if (chosen.life == life + alt.life) {
            return {};
        }
    }
    return QStringLiteral("wrong life: pays %1 life, cost is %2").arg(chosen.life).arg(life + fitting.first().life);
}

std::optional<BeholdExileCost> takeBeholdExile(QList<CostModifier> &modifiers)
{
    std::optional<BeholdExileCost> found;
    int modifierIndex = -1;
    int partIndex = -1;
    for (int i = 0; i < modifiers.size(); ++i) {
        for (int j = 0; j < modifiers[i].extraParts.size(); ++j) {
            const CostPart &part = modifiers[i].extraParts[j];
            if (part.kind != QLatin1String("BeholdExile")) {
                continue;
            }
            const QString selector = part.selector.trimmed();
            if (found || part.amountIsX || part.amount < 1 || selector.isEmpty()) {
                return std::nullopt;
            }
            BeholdExileCost behold;
            behold.count = part.amount;
            behold.selector = ValidSelector::parse(selector);
            behold.raw = part.raw;
            if (!behold.selector.isSupported()) {
                return std::nullopt;
            }
            found = behold;
            modifierIndex = i;
            partIndex = j;
        }
    }
    if (found) {
        modifiers[modifierIndex].extraParts.removeAt(partIndex);
    }
    return found;
}

} // namespace rules
