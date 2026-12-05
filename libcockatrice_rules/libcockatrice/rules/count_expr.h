#ifndef COCKATRICE_RULES_COUNT_EXPR_H
#define COCKATRICE_RULES_COUNT_EXPR_H

#include "valid_selector.h"

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include <memory>
#include <optional>

namespace rules
{

/**
 * What a count can see, seen from one source (docs/forge-rules.md, step 6). "You" is the source's
 * controller. The server fills it per source, because CardFacts::isSource differs for each.
 */
struct BoardView
{
    QList<CardFacts> battlefield; ///< every permanent; face-down ones carry no types
    QList<CardFacts> yourGraveyard;
    QList<CardFacts> oppGraveyards; ///< every opponent's graveyard together
    /// The power of the effect's one targeted card, for `Targeted$CardPower`; unset when there is no card target
    /// or its power isn't known.
    std::optional<int> targetPower;
    int yourHandSize = 0;
    QList<int> oppHandSizes; ///< one entry per opponent; hand contents are hidden, only sizes are known
};

/**
 * A Forge count expression, the subset the server evaluates: `Count$Valid Creature.YouCtrl`,
 * `Count$ValidGraveyard Card.YouOwn`, `Count$ValidBattlefield,Graveyard <sel>`, `Count$ValidHand` (sizes
 * only), `Count$NumInAllHands`, `Count$Domain`, `Targeted$CardPower`, `Number$3` and `SVar$Name`, each followed by any of the
 * suffixes `/Plus.N`, `/Minus.N`, `/Times.N`, `/NMinus.N`, `/LimitMax.N`, `/LimitMin.N`, `/Twice`,
 * `/Thrice`, `/HalfUp`, `/HalfDown` (N an integer or the name of another SVar).
 *
 * Anything else makes the expression unsupported and the card that uses it stays manual.
 */
class CountExpr
{
public:
    /// @p svars resolves `SVar$Name` and named suffix operands (the face's SVars).
    static CountExpr parse(const QString &text, const QMap<QString, QString> &svars);
    /// Parses an amount parameter such as `NumDmg$ X`: an expression (`Count$...`, `Targeted$CardPower`,
    /// `Number$3`), or the name of an SVar holding one. Plain integers are the caller's business.
    static CountExpr parseAmount(const QString &text, const QMap<QString, QString> &svars);
    /// The expression reads the targeted card (`Targeted$CardPower`), so it needs the effect to have a target.
    [[nodiscard]] bool usesTarget() const;

    [[nodiscard]] bool isSupported() const
    {
        return unsupported.isEmpty() && root != nullptr;
    }
    /// Why it can't be evaluated: `count:<head>`, `count-math:<op>`, `svar-missing:<name>`, `valid:<part>`.
    QStringList unsupported;

    /// The value, or nullopt when it can't be known (a counted card of unknown type, hidden cards).
    [[nodiscard]] std::optional<int> evaluate(const BoardView &board) const;

    struct Node;

private:
    std::shared_ptr<const Node> root;
};

} // namespace rules

#endif
