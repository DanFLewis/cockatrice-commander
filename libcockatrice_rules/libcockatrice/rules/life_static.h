#ifndef COCKATRICE_RULES_LIFE_STATIC_H
#define COCKATRICE_RULES_LIFE_STATIC_H

#include "card_script.h"

#include <QStringList>

namespace rules
{

/// `Mode$ CantChangeLife / CantGainLife / CantLoseLife` (CR 119.7, 119.8): which players' life totals a static locks,
/// relative to the static's controller.
struct LifeStatic
{
    enum Players
    {
        You,
        Opponents,
        Everyone
    };

    bool present = false;
    bool stopsGain = false;
    bool stopsLoss = false;
    Players players = You;
    QStringList reasons; ///< why the static stays manual

    [[nodiscard]] bool supported() const
    {
        return present && reasons.isEmpty();
    }
    static LifeStatic parse(const ScriptAbility &ability);
};

} // namespace rules

#endif
