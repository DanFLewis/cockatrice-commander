#include "parsed_specs.h"

#include <QMutex>
#include <QMutexLocker>

namespace rules
{

namespace
{
QMutex &cacheMutex()
{
    static QMutex mutex;
    return mutex;
}

/// Index of @p line within @p list when it is one of its elements (same address), else -1.
int indexIn(const QList<ScriptAbility> &list, const ScriptAbility &line)
{
    if (list.isEmpty() || &line < list.constData() || &line >= list.constData() + list.size()) {
        return -1;
    }
    return int(&line - list.constData());
}
} // namespace

const ParsedSpecs &parsedSpecs(const CardFace &face)
{
    QMutexLocker locker(&cacheMutex());
    std::shared_ptr<const ParsedSpecs> &slot = face.specCache.parsed;
    if (!slot || slot->triggers.size() != face.triggers.size() ||
        slot->replacements.size() != face.replacements.size()) {
        auto fresh = std::make_shared<ParsedSpecs>();
        for (const ScriptAbility &t : face.triggers) {
            fresh->triggers.append(TriggerSpec::parse(t));
        }
        for (const ScriptAbility &r : face.replacements) {
            fresh->replacements.append(ReplacementSpec::parse(face, r));
        }
        slot = fresh;
    }
    return *slot;
}

TriggerSpec cachedTriggerSpec(const CardFace &face, const ScriptAbility &line)
{
    const int index = indexIn(face.triggers, line);
    return index >= 0 ? parsedSpecs(face).triggers.at(index) : TriggerSpec::parse(line);
}

ReplacementSpec cachedReplacementSpec(const CardFace &face, const ScriptAbility &line)
{
    const int index = indexIn(face.replacements, line);
    return index >= 0 ? parsedSpecs(face).replacements.at(index) : ReplacementSpec::parse(face, line);
}

} // namespace rules
