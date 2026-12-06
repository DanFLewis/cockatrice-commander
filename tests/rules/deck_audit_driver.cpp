// Deck audit: how much of a set of decks the rules engine automates, and which blocking reasons matter most.
//
// Reads every docs/priority-decks/*.txt (format in docs/priority-decks/README.md) and, optionally, the .cod / .txt
// decks in --extra-decks-dir <path> (or env DECK_AUDIT_EXTRA_DECKS_DIR). Each card is weighted by the number of
// decks running it. Needs FORGE_CARDSFOLDER (skips otherwise). Writes the report to DECK_AUDIT_REPORT and the
// per-card table to DECK_AUDIT_TSV when set (otherwise to the test's temp dir).
//
//   FORGE_CARDSFOLDER=<cardsfolder> DECK_AUDIT_REPORT=deck-audit.md DECK_AUDIT_TSV=deck-audit-cards.tsv \
//     deck_audit_driver --extra-decks-dir <dir of .cod files>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamReader>
#include <algorithm>
#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/script_support.h>

using namespace rules;

namespace
{
struct Deck
{
    QString name;
    QString file;
    QStringList commanders;
    int votes = 1; ///< `# votes: N`: how many submitters sent this deck (S2 bumps it on duplicates).
    QMap<QString, int> cards; ///< Non-basic cards, name -> copies.
};

bool isBasic(const QString &name)
{
    static const QSet<QString> basics = {"plains", "island", "swamp", "mountain", "forest", "wastes"};
    QString n = name.toLower();
    if (n.startsWith("snow-covered "))
        n = n.mid(13);
    return basics.contains(n);
}

/// Parses the docs/priority-decks format: `# key: value` headers, then `N Card Name` lines.
Deck parsePriorityDeck(const QString &text, const QString &file)
{
    Deck deck;
    deck.file = file;
    deck.name = QFileInfo(file).completeBaseName();
    static const QRegularExpression header(R"(^#\s*(\w+)\s*:\s*(.*)$)");
    static const QRegularExpression cardLine(R"(^(\d+)\s*x?\s+(.+)$)");
    for (const QString &raw : text.split('\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        if (line.startsWith('#')) {
            const auto m = header.match(line);
            if (!m.hasMatch())
                continue;
            const QString key = m.captured(1).toLower(), value = m.captured(2).trimmed();
            if (key == "name")
                deck.name = value;
            else if (key == "commander")
                for (const QString &c : value.split(QRegularExpression(R"(\s+[/+]\s+)"), Qt::SkipEmptyParts))
                    deck.commanders << c.trimmed(); // repeated lines accumulate; ` / ` or ` + ` separate partners
            else if (key == "votes")
                deck.votes = std::max(1, value.toInt()); // repeated `# issue:` / other keys are ignored
            continue;
        }
        const auto m = cardLine.match(line);
        if (!m.hasMatch() || isBasic(m.captured(2).trimmed()))
            continue;
        deck.cards[m.captured(2).trimmed()] += m.captured(1).toInt();
    }
    return deck;
}

/// Cockatrice .cod: `main` zone cards, `side` zone is the commander zone.
Deck parseCodDeck(const QByteArray &xml, const QString &file)
{
    Deck deck;
    deck.file = file;
    deck.name = QFileInfo(file).completeBaseName();
    QXmlStreamReader r(xml);
    QString zone;
    while (!r.atEnd()) {
        r.readNext();
        if (!r.isStartElement())
            continue;
        if (r.name() == u"deckname") {
            const QString n = r.readElementText().trimmed();
            if (!n.isEmpty())
                deck.name = n;
        } else if (r.name() == u"zone") {
            zone = r.attributes().value("name").toString();
        } else if (r.name() == u"card") {
            const QString name = r.attributes().value("name").toString();
            if (zone == "side")
                deck.commanders << name;
            if (zone == "tokens" || isBasic(name))
                continue;
            deck.cards[name] += std::max(1, r.attributes().value("number").toInt());
        }
    }
    deck.commanders.sort();
    return deck;
}

QList<Deck> loadDecks(const QString &dir)
{
    QList<Deck> decks;
    QStringList files;
    QDirIterator it(dir, {"*.txt", "*.cod"}, QDir::Files);
    while (it.hasNext())
        files << it.next();
    files.sort();
    for (const QString &path : files) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QByteArray data = f.readAll();
        if (path.endsWith(".cod"))
            decks << parseCodDeck(data, path);
        else if (QFileInfo(path).fileName().compare("README.txt", Qt::CaseInsensitive) != 0)
            decks << parsePriorityDeck(QString::fromUtf8(data), path);
    }
    return decks;
}

/// Same commander set and card multiset (names folded) means the same deck; it counts once.
QByteArray deckSignature(const Deck &deck)
{
    QStringList parts;
    QStringList cmd;
    for (const QString &c : deck.commanders)
        cmd << CardScriptLibrary::foldName(c);
    cmd.sort();
    parts << "commander:" + cmd.join('|');
    QMap<QString, int> folded;
    for (auto it = deck.cards.cbegin(); it != deck.cards.cend(); ++it)
        folded[CardScriptLibrary::foldName(it.key())] += it.value();
    for (auto it = folded.cbegin(); it != folded.cend(); ++it)
        parts << QString::number(it.value()) + " " + it.key();
    return QCryptographicHash::hash(parts.join('\n').toUtf8(), QCryptographicHash::Sha256).toHex();
}

QString extraDecksDir()
{
    const auto &argv = ::testing::internal::GetArgvs();
    for (size_t i = 0; i < argv.size(); ++i) {
        const QString a = QString::fromStdString(argv[i]);
        if (a == "--extra-decks-dir" && i + 1 < argv.size())
            return QString::fromStdString(argv[i + 1]);
        if (a.startsWith("--extra-decks-dir="))
            return a.mid(18);
    }
    return qEnvironmentVariable("DECK_AUDIT_EXTRA_DECKS_DIR");
}

QString pct(int a, int b)
{
    return QString::number(b ? 100.0 * a / b : 0.0, 'f', 1) + "%";
}

struct CardResult
{
    QString tier;
    QStringList reasons;
    int decks = 0;
};
} // namespace

TEST(DeckAuditParse, PriorityFormat)
{
    const Deck d = parsePriorityDeck("# name: Test Deck\n# commander: Partner A / Partner B\n# url: https://x\n"
                                     "1 Sol Ring\n\n1 Forest\n10 Snow-Covered Island\n2x Lightning Bolt\n"
                                     "1 Dusk // Dawn\n",
                                     "test.txt");
    EXPECT_EQ(d.name, "Test Deck");
    EXPECT_EQ(d.commanders, (QStringList{"Partner A", "Partner B"}));
    EXPECT_EQ(d.votes, 1);
    EXPECT_EQ(d.cards.size(), 3); // basics skipped
    EXPECT_EQ(d.cards["Lightning Bolt"], 2);
    EXPECT_TRUE(d.cards.contains("Dusk // Dawn"));
}

TEST(DeckAuditParse, SyncScriptHeaders)
{
    const Deck d = parsePriorityDeck("# name: N\n# commander: A + B\n# issue: o/r#1\n# issue: o/r#2\n# votes: 3\n1 Sol Ring\n",
                                     "s.txt");
    EXPECT_EQ(d.commanders, (QStringList{"A", "B"}));
    EXPECT_EQ(d.votes, 3);
    EXPECT_EQ(d.cards.size(), 1);
}

TEST(DeckAuditParse, DuplicateSignature)
{
    const Deck a = parsePriorityDeck("# commander: A\n1 Sol Ring\n1 Arcane Signet\n", "a.txt");
    const Deck b = parsePriorityDeck("# commander: a\n1 Arcane Signet\n1 Sol  Ring\n", "b.txt");
    const Deck c = parsePriorityDeck("# commander: A\n1 Sol Ring\n", "c.txt");
    EXPECT_EQ(deckSignature(a), deckSignature(b));
    EXPECT_NE(deckSignature(a), deckSignature(c));
}

TEST(DeckAuditParse, CodDeck)
{
    const Deck d = parseCodDeck("<cockatrice_deck><deckname>X</deckname><zone name=\"main\"><card number=\"1\" "
                                "name=\"Sol Ring\"/><card number=\"20\" name=\"Forest\"/></zone><zone "
                                "name=\"side\"><card number=\"1\" name=\"Boss\"/></zone></cockatrice_deck>",
                                "x.cod");
    EXPECT_EQ(d.name, "X");
    EXPECT_EQ(d.commanders, QStringList{"Boss"});
    EXPECT_EQ(d.cards.size(), 2); // Sol Ring, Boss
}

TEST(DeckAudit, Report)
{
    const QString folder = qEnvironmentVariable("FORGE_CARDSFOLDER");
    if (folder.isEmpty())
        GTEST_SKIP() << "FORGE_CARDSFOLDER not set";

    QString decksDir = qEnvironmentVariable("DECK_AUDIT_DECKS");
    if (decksDir.isEmpty())
        decksDir = QFileInfo(QString::fromUtf8(__FILE__)).dir().absoluteFilePath("../../docs/priority-decks");
    QList<Deck> loaded = loadDecks(decksDir);
    if (const QString extra = extraDecksDir(); !extra.isEmpty())
        loaded += loadDecks(extra);

    QList<Deck> decks;
    QSet<QByteArray> seen;
    for (const Deck &d : loaded)
        if (!d.cards.isEmpty() && !seen.contains(deckSignature(d))) {
            seen.insert(deckSignature(d));
            decks << d;
        }
    ASSERT_FALSE(decks.isEmpty()) << "no decks under " << decksDir.toStdString();

    CardScriptLibrary library;
    library.index(folder);

    QMap<QString, int> deckCount;
    for (const Deck &d : decks)
        for (auto it = d.cards.cbegin(); it != d.cards.cend(); ++it)
            deckCount[it.key()] += d.votes;

    QMap<QString, CardResult> results;
    QStringList unresolved;
    for (auto it = deckCount.cbegin(); it != deckCount.cend(); ++it) {
        const auto found = library.find(it.key());
        if (!found.script) {
            unresolved << it.key();
            continue;
        }
        QSet<QString> reasons;
        QSet<QString> tiers;
        for (const CardFace &face : found.script->faces) {
            const FaceSupport support = checkSupport(face);
            QSet<QString> faceReasons(support.vetoReasons.cbegin(), support.vetoReasons.cend());
            for (const AbilitySupport &a : support.abilities)
                for (const QString &r : a.reasons)
                    faceReasons.insert(r);
            tiers << (faceReasons.isEmpty() ? "full" : support.anythingAutomated(face) ? "partial" : "manual");
            reasons |= faceReasons;
        }
        CardResult res;
        res.decks = it.value();
        res.tier = tiers == QSet<QString>{"full"} ? "full" : tiers == QSet<QString>{"manual"} ? "manual" : "partial";
        res.reasons = QStringList(reasons.cbegin(), reasons.cend());
        res.reasons.sort();
        results[it.key()] = res;
    }

    int n = results.size(), slotTotal = 0;
    QMap<QString, int> tierCount, tierWeight;
    struct Reason
    {
        int weight = 0, cards = 0, soleWeight = 0, soleCards = 0;
        QSet<int> decks;
        QStringList examples, soleExamples;
    };
    QMap<QString, Reason> reasonStats;
    QList<QString> byWeight = results.keys();
    std::stable_sort(byWeight.begin(), byWeight.end(), [&](const QString &a, const QString &b) {
        return results[a].decks > results[b].decks;
    });
    for (const QString &c : byWeight) {
        const CardResult &r = results[c];
        slotTotal += r.decks;
        ++tierCount[r.tier];
        tierWeight[r.tier] += r.decks;
        for (const QString &reason : r.reasons) {
            Reason &s = reasonStats[reason];
            s.weight += r.decks;
            ++s.cards;
            s.examples << c;
            if (r.reasons.size() == 1) {
                s.soleWeight += r.decks;
                ++s.soleCards;
                s.soleExamples << c;
            }
            for (int i = 0; i < decks.size(); ++i)
                if (decks[i].cards.contains(c))
                    s.decks.insert(i);
        }
    }
    QList<QPair<QString, Reason>> byReason, bySole;
    for (auto it = reasonStats.cbegin(); it != reasonStats.cend(); ++it) {
        byReason << qMakePair(it.key(), it.value());
        if (it->soleCards)
            bySole << qMakePair(it.key(), it.value());
    }
    std::stable_sort(byReason.begin(), byReason.end(), [](const auto &a, const auto &b) {
        return a.second.weight > b.second.weight;
    });
    std::stable_sort(bySole.begin(), bySole.end(), [](const auto &a, const auto &b) {
        return a.second.soleWeight > b.second.soleWeight;
    });
    auto ex = [](const QStringList &l) { return l.mid(0, 3).join(", "); };

    QStringList o;
    o << QString("# Deck audit: automation of %1 priority decks\n").arg(decks.size());
    o << QString("Generated by `tests/rules/deck_audit_driver.cpp` (`checkSupport`) against the Forge cardsfolder. "
                 "Decks: `docs/priority-decks/*.txt`%1. Duplicate decks (same commander and card multiset) count "
                 "once; basic lands skipped. Each card is weighted by the number of decks running it (a deck's `# votes:` counts that many times). Tier "
                 "definitions as in docs/forge-coverage.md (full = no blocking reason on any face; manual = nothing "
                 "automated and something blocked; partial otherwise).\n")
                 .arg(extraDecksDir().isEmpty() ? QString() : QString(" plus `%1`").arg(extraDecksDir()));
    o << "## a. Totals\n";
    o << QString("- Decks: %1; non-basic card slots across decks: %2").arg(decks.size()).arg(slotTotal);
    o << QString("- Unique non-basic cards: **%1** (%2 not found in the cardsfolder)").arg(n).arg(unresolved.size());
    for (const char *t : {"full", "partial", "manual"})
        o << QString("- %1: **%2** (%3)").arg(QString(t), QString::number(tierCount[t]), pct(tierCount[t], n));
    o << QString("- Weighted by deck-slots (%1): full %2 (%3), partial %4 (%5), manual %6 (%7)\n")
             .arg(slotTotal).arg(tierWeight["full"]).arg(pct(tierWeight["full"], slotTotal)).arg(tierWeight["partial"])
             .arg(pct(tierWeight["partial"], slotTotal)).arg(tierWeight["manual"]).arg(pct(tierWeight["manual"], slotTotal));
    o << "## c. Top 40 blocking reasons weighted by decks\n";
    o << "| # | Reason | Weight | Cards | Decks | Sole (weight) | Example cards |\n|--:|---|--:|--:|--:|--:|---|";
    for (int i = 0; i < std::min<int>(40, byReason.size()); ++i) {
        const auto &[r, s] = byReason[i];
        o << QString("| %1 | `%2` | %3 | %4 | %5 | %6 (%7) | %8 |")
                 .arg(i + 1).arg(r).arg(s.weight).arg(s.cards).arg(s.decks.size()).arg(s.soleCards)
                 .arg(s.soleWeight).arg(ex(s.examples));
    }
    o << "\n### Top 15 by sole-blocker weight\n";
    o << "| # | Reason | Sole cards | Sole weight | Example sole cards |\n|--:|---|--:|--:|---|";
    for (int i = 0; i < std::min<int>(15, bySole.size()); ++i) {
        const auto &[r, s] = bySole[i];
        o << QString("| %1 | `%2` | %3 | %4 | %5 |").arg(i + 1).arg(r).arg(s.soleCards).arg(s.soleWeight)
                 .arg(ex(s.soleExamples));
    }
    o << QString("\nDistinct blocking reasons across the %1 cards: %2.\n").arg(n).arg(reasonStats.size());
    o << "## d. Per-deck automation\n\n| Deck | Commander(s) | Cards | Full | Partial | Manual | Full % |\n"
         "|---|---|--:|--:|--:|--:|--:|";
    QList<QPair<double, QString>> rows;
    for (const Deck &d : decks) {
        QMap<QString, int> cc;
        int total = 0;
        for (auto it = d.cards.cbegin(); it != d.cards.cend(); ++it)
            if (results.contains(it.key())) {
                ++cc[results[it.key()].tier];
                ++total;
            }
        rows << qMakePair(total ? double(cc["full"]) / total : 0.0,
                          QString("| %1 | %2 | %3 | %4 | %5 | %6 | %7 |")
                              .arg(d.name, d.commanders.join(", ")).arg(total).arg(cc["full"]).arg(cc["partial"])
                              .arg(cc["manual"]).arg(pct(cc["full"], total)));
    }
    std::stable_sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (const auto &r : rows)
        o << r.second;
    if (!unresolved.isEmpty())
        o << "\n## Not found in the cardsfolder\n\n" + unresolved.join(", ");

    QStringList tsv;
    tsv << "name\tdecks\ttier\talt_mode\tkeywords\tblocking_reasons";
    QList<QString> rowsByName = byWeight;
    std::stable_sort(rowsByName.begin(), rowsByName.end(), [&](const QString &a, const QString &b) {
        return results[a].decks != results[b].decks ? results[a].decks > results[b].decks : a < b;
    });
    for (const QString &c : rowsByName)
        tsv << QString("%1\t%2\t%3\t\t\t%4").arg(c).arg(results[c].decks).arg(results[c].tier)
                   .arg(results[c].reasons.join(" ; "));

    auto write = [](const QString &envName, const QString &fallback, const QStringList &lines) {
        QString path = qEnvironmentVariable(envName.toUtf8().constData());
        if (path.isEmpty())
            path = QDir::temp().absoluteFilePath(fallback);
        QFile f(path);
        ASSERT_TRUE(f.open(QIODevice::WriteOnly | QIODevice::Text)) << path.toStdString();
        f.write(lines.join('\n').toUtf8() + "\n");
        std::cout << "wrote " << path.toStdString() << "\n";
    };
    write("DECK_AUDIT_REPORT", "deck-audit.md", o);
    write("DECK_AUDIT_TSV", "deck-audit-cards.tsv", tsv);
    EXPECT_GT(n, 0);
}
