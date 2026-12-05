#include "card_script_library.h"

#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>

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

void CardScriptLibrary::indexText(const QString &path, const QString &text)
{
    // Only the names are needed here; the full parse waits for the first find().
    QStringList names;
    QStringList subtypes;
    bool split = false;
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1String("Name:"))) {
            names.append(line.mid(5).trimmed());
        } else if (line == QLatin1String("AlternateMode:Split")) {
            split = true;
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
    for (const QString &name : names) {
        byName.insert(name.toLower(), {path, name});
    }
    if (split && names.size() == 2) {
        byName.insert((names[0] + QStringLiteral(" // ") + names[1]).toLower(), {path, {}});
    }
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
        const auto it = byName.constFind(cardName.toLower());
        if (it == byName.constEnd()) {
            return {};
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
