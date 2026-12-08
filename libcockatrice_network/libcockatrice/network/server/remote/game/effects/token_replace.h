// DOUBLE-TOKEN: the "creates twice that many of those tokens instead" replacement (rules::ReplacementSpec::TokenAmountLine).
// One entry point shared by every handler that plans tokens; the plans are scaled before any step is recorded, so the
// extra tokens are created, counted against the 100 token cap and undone like the ones the effect asked for.

#ifndef TOKEN_REPLACE_H
#define TOKEN_REPLACE_H

#include "../effect_support.h"

namespace effectsupport
{

/// What @p count tokens with @p facts (what one token will be) become when created under @p owner, after every
/// permanent's TokenAmountLine. Lines multiply, so their order never changes the result (a doubling and a tripling
/// make six whichever the owner chooses first). Returns false, with @p reason set, when a line can't be judged
/// (the selector needs types the server doesn't know), so the effect stays manual.
bool replacedTokenCount(const rules::CardScriptLibrary &library,
                        const QList<Server_Player *> &players,
                        const Server_Player *owner,
                        const rules::CardFacts &facts,
                        int count,
                        int *out,
                        QString *reason,
                        bool allowAddToken = false);

/// With @p allowAddToken false (every caller but applyTokenReplacements) a matching `Type$ AddToken` line ("those
/// tokens plus an additional Food token") can't be applied, so it refuses with a reason and the effect stays manual.

/// Scales every batch of @p plan (made by planTokens under @p owner). @p plan.total is kept to the whole resolve:
/// the 100 token cap applies to the scaled amounts. A matching `Type$ AddToken` line then adds one batch of its own
/// token (`Amount$`, or "that many" of the matching tokens when omitted). MTG 616.1 lets the creating player order
/// several token replacements, so an AddToken line that applies together with a multiplier or another AddToken line
/// refuses instead of picking an order. Returns the reason the plan can't be applied, or empty.
QString applyTokenReplacements(const rules::CardScriptLibrary &library,
                               const QList<Server_Player *> &players,
                               const Server_Player *owner,
                               TokenPlan &plan);

} // namespace effectsupport

#endif
