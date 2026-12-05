#include "cost_payment.h"

#include <QMap>
#include <climits>

namespace rules
{

namespace
{

const char kTypeLetters[] = "WUBRGC";

/// The mana a cost asks for, split into what is fixed per type, generic, and hybrid groups still to pick.
struct ManaNeeds
{
    ManaPool fixed;
    int generic = 0;
    struct HybridGroup
    {
        int first = 0;
        int second = 0;
        int count = 0;
    };
    QList<HybridGroup> hybrids;
    bool valid = true; ///< false when a shard names a type outside `WUBRGC`

    [[nodiscard]] int manaCount() const
    {
        int n = fixed.total() + generic;
        for (const HybridGroup &h : hybrids) {
            n += h.count;
        }
        return n;
    }
};

ManaNeeds needsOf(const ManaCost &mana)
{
    ManaNeeds needs;
    QMap<QString, int> hybridCounts;
    for (const ManaShard &s : mana.shards) {
        switch (s.kind) {
            case ManaShard::Generic:
                needs.generic += s.generic;
                break;
            case ManaShard::Colored: {
                const int i = ManaPool::indexOf(s.colors.isEmpty() ? QChar() : s.colors.at(0));
                if (i < 0) {
                    needs.valid = false;
                } else {
                    ++needs.fixed.at(i);
                }
                break;
            }
            case ManaShard::Colorless:
                ++needs.fixed.c;
                break;
            case ManaShard::Hybrid:
                ++hybridCounts[s.colors];
                break;
            default:
                needs.valid = false; // X, snow, twobrid, Phyrexian: Unsupported before we get here
                break;
        }
    }
    for (auto it = hybridCounts.cbegin(); it != hybridCounts.cend(); ++it) {
        const QString &colors = it.key();
        ManaNeeds::HybridGroup group;
        group.first = colors.size() == 2 ? ManaPool::indexOf(colors.at(0)) : -1;
        group.second = colors.size() == 2 ? ManaPool::indexOf(colors.at(1)) : -1;
        group.count = it.value();
        if (group.first < 0 || group.second < 0) {
            needs.valid = false;
            continue;
        }
        needs.hybrids.append(group);
    }
    return needs;
}

/// Every distinct fixed requirement once each hybrid shard has picked a side.
QList<ManaPool> hybridAssignments(const ManaNeeds &needs)
{
    QList<ManaPool> result{needs.fixed};
    for (const ManaNeeds::HybridGroup &group : needs.hybrids) {
        QList<ManaPool> next;
        for (const ManaPool &base : result) {
            for (int firstCount = 0; firstCount <= group.count; ++firstCount) {
                ManaPool p = base;
                p.at(group.first) += firstCount;
                p.at(group.second) += group.count - firstCount;
                if (!next.contains(p)) {
                    next.append(p);
                }
            }
        }
        result = next;
    }
    return result;
}

/// Why v1 can't pay @p cost: `Cost::unsupportedReasons()`, plus `cost:no-cost` and `cost:unknown` for
/// `no cost` and mana that did not parse.
QStringList unsupportedOf(const Cost &cost)
{
    if (cost.mana.noCost) {
        return {QStringLiteral("cost:no-cost")};
    }
    QStringList reasons = cost.unsupportedReasons();
    // needsOf() is only trusted once the shard kinds are all v1 ones (X, Phyrexian, ... already have a reason).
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
    const ManaPool available = nonNegative(pool);
    QList<ManaPool> spends;
    bool ambiguous = false;
    int bestShortfall = INT_MAX;
    QStringList bestReasons;
    for (const ManaPool &fixed : hybridAssignments(needs)) {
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
        if (needs.generic > rest.total()) {
            shortfall += needs.generic - rest.total();
            missing.append(QStringLiteral("short:generic"));
        }
        if (shortfall > 0) {
            if (shortfall < bestShortfall) {
                bestShortfall = shortfall;
                bestReasons = missing;
            }
            continue;
        }
        ManaPool spend = fixed;
        if (needs.generic > 0) {
            int typesLeft = 0;
            int onlyType = -1;
            for (int i = 0; i < ManaPool::TypeCount; ++i) {
                if (rest.at(i) > 0) {
                    ++typesLeft;
                    onlyType = i;
                }
            }
            if (rest.total() == needs.generic) {
                for (int i = 0; i < ManaPool::TypeCount; ++i) {
                    spend.at(i) += rest.at(i);
                }
            } else if (typesLeft == 1) {
                spend.at(onlyType) += needs.generic;
            } else {
                ambiguous = true;
                continue;
            }
        }
        if (!spends.contains(spend)) {
            spends.append(spend);
        }
    }

    if (spends.isEmpty() && !ambiguous) {
        plan.status = PaymentPlan::Insufficient;
        plan.shortfall = bestShortfall;
        plan.reasons = bestReasons;
    } else if (!ambiguous && spends.size() == 1) {
        plan.status = PaymentPlan::Forced;
        plan.payment.spend = spends.first();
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
    const int cost = needs.manaCount();
    const int paid = chosen.spend.total();
    if (paid > cost) {
        return QStringLiteral("overpaid: pays %1 mana, cost is %2").arg(paid).arg(cost);
    }
    if (paid < cost) {
        return QStringLiteral("underpaid: pays %1 mana, cost is %2").arg(paid).arg(cost);
    }

    // The total matches, so the colours fit when some hybrid choice has every fixed type covered; the
    // rest then pays the generic part exactly.
    int bestMissing = INT_MAX;
    QStringList bestTypes;
    for (const ManaPool &fixed : hybridAssignments(needs)) {
        int missing = 0;
        QStringList types;
        for (int i = 0; i < ManaPool::TypeCount; ++i) {
            const int deficit = fixed.at(i) - chosen.spend.at(i);
            if (deficit > 0) {
                missing += deficit;
                types.append(QString::number(deficit) + ManaPool::letter(i));
            }
        }
        if (missing == 0) {
            bestMissing = 0;
            break;
        }
        if (missing < bestMissing) {
            bestMissing = missing;
            bestTypes = types;
        }
    }
    if (bestMissing > 0) {
        return QStringLiteral("wrong colour: needs %1 more").arg(bestTypes.join(QLatin1Char(' ')));
    }

    const int life = lifeOf(effectiveCost);
    if (chosen.life != life) {
        return QStringLiteral("wrong life: pays %1 life, cost is %2").arg(chosen.life).arg(life);
    }
    return {};
}

} // namespace rules
