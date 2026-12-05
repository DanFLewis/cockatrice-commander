#ifndef SERVER_DEFINED_RESOLVER_H
#define SERVER_DEFINED_RESOLVER_H

#include "effect_handler.h"

#include <QList>
#include <QString>

namespace rules
{
struct DefinedSpec;
}

/**
 * One reader for the card-valued `Defined$` forms (DEFINED-S1; the parser is rules::DefinedSpec). It works on the
 * EffectPlanContext a link is planned with, so the resolver's built-in effects and the effect handlers share it.
 * Planning only: it changes nothing.
 */
namespace definedresolver
{

/// Finds the cards @p spec names for a link whose cards are in the zone @p zoneName (ZoneNames::TABLE or GRAVE) and
/// appends them to @p out with the player whose zone each is in. Returns the refusal reason (the resolve stays
/// manual, nothing has changed) or an empty string. A `Remembered` link with nothing remembered, or a `Valid`
/// selector that matches nothing, is not a refusal: @p out stays empty.
QString resolveCards(const rules::DefinedSpec &spec,
                     const EffectPlanContext &ctx,
                     const QString &zoneName,
                     QList<EffectTarget> &out);

} // namespace definedresolver

#endif
