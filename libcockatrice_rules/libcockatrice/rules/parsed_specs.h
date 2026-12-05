#ifndef COCKATRICE_RULES_PARSED_SPECS_H
#define COCKATRICE_RULES_PARSED_SPECS_H

#include "card_script.h"
#include "replacement_spec.h"
#include "trigger_spec.h"

#include <QList>

namespace rules
{

/// The `T:` and `R:` lines of one CardFace in parsed form, in the order of CardFace::triggers and
/// CardFace::replacements. Built the first time a face is asked for and kept on the face, so the per-command
/// watcher and replacement scans do not parse the same strings again.
///
/// Library scripts are never edited after loading, so the cache is not invalidated; if the number of lines on the
/// face changes (a test edits one) it is rebuilt. A copy of a CardFace starts with an empty cache.
/// ManaAbility parsing does not exist on commander-rules yet; its cache joins this struct with that slice.
struct ParsedSpecs
{
    QList<TriggerSpec> triggers;
    QList<ReplacementSpec> replacements;
};

/// The parsed lines of @p face. The reference stays valid while @p face does. Safe from several game threads.
const ParsedSpecs &parsedSpecs(const CardFace &face);

/// TriggerSpec::parse(@p line) for a line that is an element of face.triggers, served from the cache; any other
/// ScriptAbility is parsed directly.
TriggerSpec cachedTriggerSpec(const CardFace &face, const ScriptAbility &line);
/// ReplacementSpec::parse(@p face, @p line), likewise.
ReplacementSpec cachedReplacementSpec(const CardFace &face, const ScriptAbility &line);

} // namespace rules

#endif
