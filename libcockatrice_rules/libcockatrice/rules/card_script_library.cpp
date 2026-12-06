#include "card_script_library.h"

#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QRegularExpression>

namespace rules
{

static QString readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

int CardScriptLibrary::index(const QString &folder)
{
    int count = 0;
    QDirIterator it(folder, {QStringLiteral("*.txt")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        indexText(path, readFile(path));
        ++count;
    }
    return count;
}

void CardScriptLibrary::addScript(const QString &path, const QString &text)
{
    {
        QMutexLocker locker(&mutex);
        inlineText.insert(path, text);
    }
    indexText(path, text);
}

QString CardScriptLibrary::foldName(const QString &name)
{
    // Accents, typographic quotes, case and the spacing around " // " differ between deck sources; none of them tell
    // two cards apart.
    const QString decomposed = name.normalized(QString::NormalizationForm_KD);
    QString folded;
    folded.reserve(decomposed.size());
    for (const QChar c : decomposed) {
        if (c.category() == QChar::Mark_NonSpacing) {
            continue;
        }
        if (c == QChar(0x2018) || c == QChar(0x2019) || c == QChar(0x02BC)) {
            folded.append(QLatin1Char('\''));
        } else if (c == QChar(0x201C) || c == QChar(0x201D)) {
            folded.append(QLatin1Char('"'));
        } else if (c == QChar(0x00C6) || c == QChar(0x00E6)) {
            folded.append(QStringLiteral("ae")); // older printings spell "Aether" with the ligature
        } else if (c == QChar(0x2013) || c == QChar(0x2014)) {
            folded.append(QLatin1Char('-'));
        } else {
            folded.append(c.toLower());
        }
    }
    static const QRegularExpression joiner(QStringLiteral("\\s*//+\\s*"));
    folded.replace(joiner, QStringLiteral(" // "));
    return folded.simplified();
}

void CardScriptLibrary::indexText(const QString &path, const QString &text)
{
    // Only the names are needed here; the full parse waits for the first find().
    QStringList names;
    QStringList faceNames; ///< One per face; a face that copies another card's face is named by CopyFaceFrom$.
    bool faceNamed = false;
    QStringList subtypes;
    QString mode;
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line == QLatin1String("ALTERNATE") || line.startsWith(QLatin1String("SPECIALIZE:"))) {
            faceNamed = false;
        } else if (line.startsWith(QLatin1String("Name:"))) {
            names.append(line.mid(5).trimmed());
            faceNames.append(names.last());
            faceNamed = true;
        } else if (line.startsWith(QLatin1String("CopyFaceFrom:"))) {
            if (!faceNamed) {
                faceNames.append(line.mid(13).trimmed());
                faceNamed = true;
            }
        } else if (line.startsWith(QLatin1String("AlternateMode:"))) {
            mode = line.mid(14).trimmed();
        } else if (line.startsWith(QLatin1String("Types:"))) {
            static const QSet<QString> notSubtypes = {"Artifact", "Battle",   "Creature",  "Enchantment", "Instant",
                                                      "Kindred",  "Land",     "Planeswalker", "Sorcery",   "Tribal",
                                                      "Legendary", "Basic",   "Snow",      "World",       "Ongoing",
                                                      "Host",     "Dungeon",  "Plane",     "Phenomenon",  "Scheme",
                                                      "Vanguard", "Conspiracy", "Attraction"};
            const QStringList words = line.mid(6).split(QLatin1Char(' '), Qt::SkipEmptyParts);
            if (words.contains(QLatin1String("Creature")) || words.contains(QLatin1String("Kindred")) ||
                words.contains(QLatin1String("Tribal"))) {
                for (const QString &word : words) {
                    if (!notSubtypes.contains(word)) {
                        subtypes.append(word);
                    }
                }
            }
        }
    }

    QMutexLocker locker(&mutex);
    allPaths.append(path);
    for (const QString &subtype : subtypes) {
        creatureTypeSet.insert(subtype);
    }
    auto add = [this](const QString &name, const Entry &entry, bool replace) {
        if (replace || !byName.contains(name.toLower())) {
            byName.insert(name.toLower(), entry);
        }
        const QString folded = foldName(name);
        if (replace || !byFoldedName.contains(folded)) {
            byFoldedName.insert(folded, entry);
        }
    };
    for (const QString &name : names) {
        add(name, {path, name}, true);
    }
    if (mode == QLatin1String("Split") && names.size() == 2) {
        add(names[0] + QStringLiteral(" // ") + names[1], {path, {}}, true);
    } else if (faceNames.size() == 2 && twoFacedModes().contains(mode)) {
        // Deck files name adventures, omens, prepare cards and some double-faced cards "Front // Back". Outside the
        // stack such a card has only its front face's characteristics, so the joined name is the front face. Never
        // replaces a card's own name.
        add(faceNames[0] + QStringLiteral(" // ") + faceNames[1], {path, faceNames[0]}, false);
    }
}

const QSet<QString> &CardScriptLibrary::twoFacedModes()
{
    static const QSet<QString> modes = {QStringLiteral("Adventure"),   QStringLiteral("Omen"),
                                        QStringLiteral("Prepare"),     QStringLiteral("Modal"),
                                        QStringLiteral("DoubleFaced"), QStringLiteral("Flip")};
    return modes;
}

int CardScriptLibrary::indexTokens(const QString &folder)
{
    int count = 0;
    QDirIterator it(folder, {QStringLiteral("*.txt")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        QMutexLocker locker(&mutex);
        tokenPaths.insert(QFileInfo(path).completeBaseName().toLower(), path);
        ++count;
    }
    return count;
}

void CardScriptLibrary::addTokenScript(const QString &key, const QString &text)
{
    const QString path = QStringLiteral("token:") + key.toLower();
    QMutexLocker locker(&mutex);
    inlineText.insert(path, text);
    tokenPaths.insert(key.toLower(), path);
}

std::shared_ptr<const CardScript> CardScriptLibrary::findToken(const QString &key) const
{
    QString path;
    {
        QMutexLocker locker(&mutex);
        path = tokenPaths.value(key.toLower());
    }
    if (path.isEmpty()) {
        return nullptr;
    }
    auto script = load(path);
    return script && !script->faces.isEmpty() ? script : nullptr;
}

int CardScriptLibrary::tokenCount() const
{
    QMutexLocker locker(&mutex);
    return static_cast<int>(tokenPaths.size());
}

std::shared_ptr<const CardScript> CardScriptLibrary::load(const QString &path) const
{
    {
        QMutexLocker locker(&mutex);
        if (const auto cached = cache.value(path)) {
            return cached;
        }
    }
    QString text;
    {
        QMutexLocker locker(&mutex);
        text = inlineText.value(path);
    }
    if (text.isNull()) {
        text = readFile(path);
    }
    auto script = std::make_shared<const CardScript>(CardScript::parse(text));

    QMutexLocker locker(&mutex);
    // Another thread may have parsed it meanwhile; keep whichever landed first.
    if (const auto cached = cache.value(path)) {
        return cached;
    }
    cache.insert(path, script);
    return script;
}

CardScriptLibrary::Lookup CardScriptLibrary::find(const QString &cardName) const
{
    Entry entry;
    {
        QMutexLocker locker(&mutex);
        auto it = byName.constFind(cardName.toLower());
        if (it == byName.constEnd()) {
            it = byFoldedName.constFind(foldName(cardName));
            if (it == byFoldedName.constEnd()) {
                return {};
            }
        }
        entry = it.value();
    }
    Lookup result;
    result.script = load(entry.path);
    result.face = entry.faceName.isEmpty() ? -1 : result.script->faceIndex(entry.faceName);
    return result;
}

int CardScriptLibrary::size() const
{
    QMutexLocker locker(&mutex);
    return static_cast<int>(allPaths.size());
}

QStringList CardScriptLibrary::paths() const
{
    QMutexLocker locker(&mutex);
    return allPaths;
}

} // namespace rules

namespace rules
{

QStringList CardScriptLibrary::creatureTypes() const
{
    QMutexLocker locker(&mutex);
    QStringList types(creatureTypeSet.begin(), creatureTypeSet.end());
    types.sort();
    return types;
}

} // namespace rules
