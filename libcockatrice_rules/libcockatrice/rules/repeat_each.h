#ifndef COCKATRICE_RULES_REPEAT_EACH_H
#define COCKATRICE_RULES_REPEAT_EACH_H

#include "card_script.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <functional>

namespace rules
{

/// `Defined$` value naming the player a RepeatEach iteration is on. The check side sees the bare name; the resolver
/// writes `RepeatEachPlayer:<player id>` into each iteration's links.
/// Not a Forge name on purpose: Forge's own `Defined$ RememberedPlayer` outside a RepeatEach has no player to resolve.
constexpr const char *kRememberedPlayer = "RepeatEachPlayer";

/// True for `RepeatEachPlayer` and `RepeatEachPlayer:<id>`.
bool isRememberedPlayer(const QString &defined);
/// The id in `RepeatEachPlayer:<id>`, or -1 when there is none.
int rememberedPlayerId(const QString &defined);

/**
 * RepeatEach over players (REPEAT-EACH). The sub-ability chain named by `RepeatSubAbility$` runs once for each
 * player (`RepeatPlayers$ Player`, `Opponent` or `Player.Opponent`), with the player the iteration is on standing in
 * for `Defined$ Player.IsRemembered` / `Defined$ Remembered`. The chain is rewritten link by link: the SubAbility$
 * links are flattened into a list and the remembered player becomes `RepeatEachPlayer[:id]`, so the ordinary
 * effect planner reads it through its player lookup. `PlayerCountRemembered$LifeTotal | CardsInHand |
 * CardsInLibrary | CardsInGraveyard` (optionally `/HalfUp` or `/HalfDown`) amounts become literals read when the
 * iteration is planned, and only in the first link of the chain (the planner reads every player's state before
 * anything runs, so a later link would see stale numbers). Everything else stays unsupported with a reason.
 */
struct RepeatEachPlan
{
    enum class Who
    {
        Players,
        Opponents,
    };
    /// A numeric parameter of a chain link whose value reads the iteration's player.
    struct Amount
    {
        int link = 0;
        QString key;
        QString stat;  ///< `LifeTotal`, `CardsInHand`, `CardsInLibrary` or `CardsInGraveyard`
        QString round; ///< empty, `HalfUp` or `HalfDown`
    };

    Who who = Who::Players;
    QList<ScriptAbility> chain; ///< SubAbility$ removed, Defined$ rewritten
    QList<Amount> amounts;
    QStringList reasons; ///< why the ability can't be automated; empty when it can

    [[nodiscard]] bool isSupported() const
    {
        return reasons.isEmpty();
    }
    /// Reads a `RepeatEach` link (its `SubAbility$` is not part of the plan: the caller follows it afterwards).
    static RepeatEachPlan parse(const ScriptAbility &link, const QMap<QString, QString> &svars);
    /// The chain for one iteration. @p playerId is -1 for the support check; @p stat reads a player stat by name.
    [[nodiscard]] QList<ScriptAbility> instantiate(int playerId, const std::function<int(const QString &stat)> &stat) const;
    /// The value of @p stat for a player with these numbers, rounded as @p round says.
    static int rounded(int value, const QString &round);
};

} // namespace rules

#endif
