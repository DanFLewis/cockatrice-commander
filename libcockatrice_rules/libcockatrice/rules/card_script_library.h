#ifndef COCKATRICE_RULES_CARD_SCRIPT_LIBRARY_H
#define COCKATRICE_RULES_CARD_SCRIPT_LIBRARY_H

#include "card_script.h"

#include <QHash>
#include <QMutex>
#include <QSet>
#include <QStringList>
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

    /// Indexes every `*.txt` under @a folder of Forge token scripts, keyed by lower-case file base name
    /// (`w_1_1_soldier`), because many scripts share a `Name:`. Returns the number indexed.
    int indexTokens(const QString &folder);
    /// Adds one token script from text, for tests.
    void addTokenScript(const QString &key, const QString &text);
    /// The parsed token script for a `TokenScript$` name, or null. Its face is faces[0].
    [[nodiscard]] std::shared_ptr<const CardScript> findToken(const QString &key) const;
    [[nodiscard]] int tokenCount() const;

    /// The script for a card name: exact (any case) first, then with accents, typographic quotes and the spacing
    /// around " // " folded away. A split card's joined name has face -1; the joined "Front // Back" name of an
    /// adventure, omen, prepare, modal or double-faced card is its front face.
    [[nodiscard]] Lookup find(const QString &cardName) const;
    /// The key find() falls back to: lower case, no accents, plain quotes, " // " spaced. For tests.
    [[nodiscard]] static QString foldName(const QString &name);
    [[nodiscard]] int size() const;
    /// Every creature subtype on a `Types:` line of a Creature, Kindred or Tribal face indexed so far, sorted. Empty when
    /// no such script was indexed (no cardsfolder).
    [[nodiscard]] QStringList creatureTypes() const;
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
    static const QSet<QString> &twoFacedModes();

    mutable QMutex mutex;
    QHash<QString, Entry> byName; ///< Keyed by lower-case name.
    QHash<QString, Entry> byFoldedName; ///< Keyed by foldName().
    QHash<QString, QString> tokenPaths; ///< Token scripts, keyed by lower-case file base name.
    QHash<QString, QString> inlineText; ///< Scripts added with addScript().
    QStringList allPaths;
    QSet<QString> creatureTypeSet;
    mutable QHash<QString, std::shared_ptr<const CardScript>> cache;
};

} // namespace rules

#endif
