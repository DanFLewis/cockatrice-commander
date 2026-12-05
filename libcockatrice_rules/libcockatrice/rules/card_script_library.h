#ifndef COCKATRICE_RULES_CARD_SCRIPT_LIBRARY_H
#define COCKATRICE_RULES_CARD_SCRIPT_LIBRARY_H

#include "card_script.h"

#include <QHash>
#include <QMutex>
#include <QString>
#include <memory>

namespace rules
{

/**
 * Index of a Forge cardsfolder. index() reads every script once to map card and face names to
 * files; find() parses a script the first time it is asked for and caches it. Safe to call
 * from several game threads.
 */
class CardScriptLibrary
{
public:
    struct Lookup
    {
        std::shared_ptr<const CardScript> script;
        /// The face the name matched, or -1 for the joined name of a split card ("Fire // Ice").
        int face = -1;
        explicit operator bool() const
        {
            return script != nullptr;
        }
    };

    /// Indexes every `*.txt` under @a folder. Returns the number of scripts indexed.
    int index(const QString &folder);
    /// Adds one script from text, for tests. @a path only needs to be unique.
    void addScript(const QString &path, const QString &text);

    [[nodiscard]] Lookup find(const QString &cardName) const;
    [[nodiscard]] int size() const;
    /// Every indexed file, for the coverage tool.
    [[nodiscard]] QStringList paths() const;
    [[nodiscard]] std::shared_ptr<const CardScript> load(const QString &path) const;

private:
    struct Entry
    {
        QString path;
        QString faceName; ///< Empty for a split card's joined name.
    };
    void indexText(const QString &path, const QString &text);

    mutable QMutex mutex;
    QHash<QString, Entry> byName; ///< Keyed by lower-case name.
    QHash<QString, QString> inlineText; ///< Scripts added with addScript().
    QStringList allPaths;
    mutable QHash<QString, std::shared_ptr<const CardScript>> cache;
};

} // namespace rules

#endif
