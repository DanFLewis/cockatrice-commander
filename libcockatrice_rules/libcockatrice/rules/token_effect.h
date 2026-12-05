#ifndef COCKATRICE_RULES_TOKEN_EFFECT_H
#define COCKATRICE_RULES_TOKEN_EFFECT_H

#include "card_script.h"

#include <QMap>
#include <QString>
#include <QStringList>

namespace rules
{

/**
 * The part of a Forge `Token` effect the server can run (docs/forge-rules.md, build order 7b):
 * integer `TokenAmount$` of each named `TokenScript$` for the caster, optionally tapped.
 * Anything else is listed in `unsupported` as a short reason for the coverage report.
 */
struct TokenEffect
{
    QStringList scripts; ///< Token script names (file base names), trimmed.
    int amount = 1;      ///< How many of each script.
    bool tapped = false;
    bool ownerIsTargetedController = false; ///< `TokenOwner$ TargetedController`: created for the targeted card/spell's controller.
    /// Non-empty when `TokenAmount$` is an expression the server computes at resolve time (the text as written);
    /// `amount` is then unused.
    QString amountExpr;
    QStringList unsupported;

    /// @p svars lets `TokenAmount$` name an SVar or `Count$...` expression CountExpr can read; without it only
    /// integers parse.
    static TokenEffect parse(const ScriptAbility &ability, const QMap<QString, QString> *svars = nullptr);
};

/// How a token made from a token script looks on the table.
struct TokenAppearance
{
    QString name;
    QString color;      ///< w/u/b/r/g, `m` for two or more colours, empty for colourless.
    QString pt;
    QString annotation; ///< Keywords, then the oracle text.
    int row = 1;        ///< Table row: 2 creatures, 0 lands, 1 everything else.
};

TokenAppearance tokenAppearance(const CardFace &face);

} // namespace rules

#endif
