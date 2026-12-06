// Deck audit: how much of a set of decks the rules engine automates, and which blocking reasons matter most.
//
// Reads every docs/priority-decks/*.txt (format in docs/priority-decks/README.md) and, optionally, the .cod / .txt
// decks in --extra-decks-dir <path> (or env DECK_AUDIT_EXTRA_DECKS_DIR). Each card is weighted by the number of
// decks running it. Needs FORGE_CARDSFOLDER (skips otherwise). Writes the report to DECK_AUDIT_REPORT and the
// per-card table to DECK_AUDIT_TSV when set (otherwise to the test's temp dir).
//
// Ranking is lexicographic: first the votes-weighted count from submitted decks, then (only to break ties) the count
// from seed decks (`# tier: seed`, the maintainer's own decks). Any blocker found in a submitted deck outranks every
// blocker found only in seed decks. Reports show the two counts in separate columns.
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
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <algorithm>
#include <functional>
#include <iostream>
#include <optional>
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
    bool seed = false; ///< `# tier: seed`: a maintainer seed deck; ranks below every submission. Default: submission.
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
            else if (key == "tier")
                deck.seed = value.compare("seed", Qt::CaseInsensitive) == 0;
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

/// Facts about a card from its Forge script (mirrors card_info in scripts/cod_to_priority_deck.py).
struct CardInfo
{
    bool legal = false; ///< legendary creature, or text saying it can be your commander
    QString partner; ///< "generic", a variant ("Friends forever"), or empty
    QStringList partnerWith; ///< folded names
    bool background = false, chooseBackground = false, doctor = false, companion = false;
};

/// Path of a card script in a Forge cardsfolder (front face name; punctuation dropped, spaces to _).
QString forgePath(const QString &folder, const QString &name)
{
    QString base = name.section("//", 0, 0).trimmed().toLower();
    base.replace(' ', '_').replace('-', '_');
    base.remove(QRegularExpression("[^a-z0-9_]"));
    return folder + "/" + base.left(1) + "/" + base + ".txt";
}

std::optional<CardInfo> cardInfo(const QString &folder, const QString &name)
{
    if (folder.isEmpty())
        return std::nullopt;
    QFile f(forgePath(folder, name));
    if (!f.open(QIODevice::ReadOnly))
        return std::nullopt;
    const QString text = QString::fromUtf8(f.readAll());
    const QString face = text.split(QRegularExpression("(?m)^ALTERNATE\\s*$")).value(0);
    QString types;
    CardInfo info;
    for (const QString &raw : face.split('\n')) {
        const QString line = raw.trimmed();
        if (line.startsWith("Types:"))
            types = line.mid(6);
        else if (line == "K:Partner")
            info.partner = "generic";
        else if (line.startsWith("K:Partner with:"))
            info.partnerWith << CardScriptLibrary::foldName(line.mid(15).section(':', 0, 0));
        else if (line.startsWith("K:Partner:"))
            info.partner = line.mid(10);
        else if (line == "K:Choose a Background")
            info.chooseBackground = true;
        else if (line == "K:Doctor's companion")
            info.companion = true;
    }
    info.legal = (types.contains("Legendary") && types.contains("Creature")) || face.contains("can be your commander");
    info.background = types.contains("Background");
    info.doctor = types.contains("Time Lord Doctor");
    return info;
}

using InfoOf = std::function<std::optional<CardInfo>(const QString &)>;

bool pairsLegally(const QString &a, const QString &b, const InfoOf &infoOf)
{
    const auto ia = infoOf(a), ib = infoOf(b);
    if (!ia || !ib)
        return false;
    if (!ia->partner.isEmpty() && ia->partner == ib->partner)
        return true;
    if (ia->partnerWith.contains(CardScriptLibrary::foldName(b)) || ib->partnerWith.contains(CardScriptLibrary::foldName(a)))
        return true;
    if ((ia->chooseBackground && ib->background) || (ib->chooseBackground && ia->background))
        return true;
    return (ia->companion && ib->doctor) || (ib->companion && ia->doctor);
}

/// Commander detection for a .cod side zone, same rules as scripts/cod_to_priority_deck.py: (1) the banner card if
/// it is in the side zone, plus one side card only if it pairs legally; (2) else the legal commanders in the side
/// zone; (3) else empty and `warning` is set (never guesses).
QStringList pickCommanders(const QStringList &side, const QString &banner, const InfoOf &infoOf, QString *warning)
{
    QString bannerName;
    for (const QString &n : side)
        if (!banner.isEmpty() && CardScriptLibrary::foldName(n) == CardScriptLibrary::foldName(banner))
            bannerName = n;
    if (!bannerName.isEmpty()) {
        QStringList mates;
        for (const QString &n : side)
            if (n != bannerName && pairsLegally(bannerName, n, infoOf))
                mates << n;
        if (mates.size() > 1 && warning)
            *warning = "banner card " + bannerName + " pairs with several side cards; took the banner alone";
        return mates.size() == 1 ? QStringList{bannerName, mates[0]} : QStringList{bannerName};
    }
    QStringList legal;
    for (const QString &n : side)
        if (const auto i = infoOf(n); i && i->legal)
            legal << n;
    if (legal.size() == 1)
        return legal;
    if (legal.size() == 2 && pairsLegally(legal[0], legal[1], infoOf))
        return legal;
    if (side.size() == 1)
        return side; // a lone side card is the commander even without card data
    if (warning)
        *warning = QString("cannot tell the commander from %1 side cards (no banner card in the side zone, %2 legal)")
                       .arg(side.size()).arg(legal.size());
    return {};
}

/// Cockatrice .cod: `main` zone cards; the `side` zone holds the commander but may also hold sideboard cards, so
/// the commander comes from pickCommanders (`cardsFolder` supplies card facts). Non-commander side cards are not in
/// the deck; if the commander cannot be told, a warning is printed and all side cards are kept.
Deck parseCodDeck(const QByteArray &xml, const QString &file, const QString &cardsFolder = QString())
{
    Deck deck;
    deck.file = file;
    deck.name = QFileInfo(file).completeBaseName();
    QXmlStreamReader r(xml);
    QString zone, banner;
    QMap<QString, int> side;
    while (!r.atEnd()) {
        r.readNext();
        if (!r.isStartElement())
            continue;
        if (r.name() == u"deckname") {
            const QString n = r.readElementText().trimmed();
            if (!n.isEmpty())
                deck.name = n;
        } else if (r.name() == u"bannerCard") {
            banner = r.readElementText().trimmed();
        } else if (r.name() == u"zone") {
            zone = r.attributes().value("name").toString();
        } else if (r.name() == u"card") {
            const QString name = r.attributes().value("name").toString();
            const int number = std::max(1, r.attributes().value("number").toInt());
            if (zone == "side")
                side[name] += number;
            else if (zone != "tokens" && !isBasic(name))
                deck.cards[name] += number;
        }
    }
    QString warning;
    deck.commanders = pickCommanders(side.keys(), banner, [&](const QString &n) { return cardInfo(cardsFolder, n); },
                                     &warning);
    if (!warning.isEmpty())
        std::cerr << "WARNING " << file.toStdString() << ": " << warning.toStdString() << "\n";
    for (auto it = side.cbegin(); it != side.cend(); ++it)
        if ((deck.commanders.isEmpty() || deck.commanders.contains(it.key())) && !isBasic(it.key()))
            deck.cards[it.key()] += it.value();
    deck.commanders.sort();
    return deck;
}

QList<Deck> loadDecks(const QString &dir, const QString &cardsFolder = QString())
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
            decks << parseCodDeck(data, path, cardsFolder);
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

/// Votes-weighted deck count, split by source. Compared lexicographically: submitted first, seed only on a tie.
struct Weight
{
    int sub = 0, seed = 0;
    int total() const { return sub + seed; }
    Weight &operator+=(const Weight &o)
    {
        sub += o.sub;
        seed += o.seed;
        return *this;
    }
};

bool outranks(const Weight &a, const Weight &b)
{
    return a.sub != b.sub ? a.sub > b.sub : a.seed > b.seed;
}

/// Weight of one deck per card it runs: a seed file counts 1 as seed weight and any votes above 1 (people who
/// submitted the same deck) as submitted weight; a non-seed deck counts all its votes as submitted.
Weight deckWeight(const Deck &d)
{
    Weight w;
    if (d.seed) {
        w.seed = 1;
        w.sub = d.votes - 1;
    } else {
        w.sub = d.votes;
    }
    return w;
}

struct CardResult
{
    QString tier;
    QStringList reasons;
    Weight weight;
};

struct Reason
{
    Weight weight, soleWeight;
    int cards = 0, soleCards = 0;
    QSet<int> decks;
    QStringList examples, soleExamples;
};

struct RankedReasons
{
    QMap<QString, Reason> stats;
    QList<QPair<QString, Reason>> byReason, bySole;
};

/// Card names ordered by weight (lexicographic), ties by name.
QList<QString> rankCards(const QMap<QString, CardResult> &results)
{
    QList<QString> names = results.keys();
    std::stable_sort(names.begin(), names.end(), [&](const QString &a, const QString &b) {
        const Weight &wa = results[a].weight, &wb = results[b].weight;
        return outranks(wa, wb) || (!outranks(wb, wa) && a < b);
    });
    return names;
}

/// Aggregates blocking reasons over the cards and ranks them (all reasons, and the ones that are a sole blocker).
RankedReasons rankReasons(const QMap<QString, CardResult> &results, const QList<Deck> &decks)
{
    RankedReasons out;
    for (const QString &c : rankCards(results)) {
        const CardResult &r = results[c];
        for (const QString &reason : r.reasons) {
            Reason &s = out.stats[reason];
            s.weight += r.weight;
            ++s.cards;
            s.examples << c;
            if (r.reasons.size() == 1) {
                s.soleWeight += r.weight;
                ++s.soleCards;
                s.soleExamples << c;
            }
            for (int i = 0; i < decks.size(); ++i)
                if (decks[i].cards.contains(c))
                    s.decks.insert(i);
        }
    }
    for (auto it = out.stats.cbegin(); it != out.stats.cend(); ++it) {
        out.byReason << qMakePair(it.key(), it.value());
        if (it->soleCards)
            out.bySole << qMakePair(it.key(), it.value());
    }
    std::stable_sort(out.byReason.begin(), out.byReason.end(),
                     [](const auto &a, const auto &b) { return outranks(a.second.weight, b.second.weight); });
    std::stable_sort(out.bySole.begin(), out.bySole.end(),
                     [](const auto &a, const auto &b) { return outranks(a.second.soleWeight, b.second.soleWeight); });
    return out;
}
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

TEST(DeckAuditParse, CodCommanderDetection)
{
    // Card scripts in a temp cardsfolder: a legend, a Partner pair, and a plain spell.
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    auto card = [&](const QString &name, const QString &body) {
        QString base = name.toLower();
        base.replace(' ', '_');
        QDir().mkpath(dir.path() + "/" + base.left(1));
        QFile f(dir.path() + "/" + base.left(1) + "/" + base + ".txt");
        ASSERT_TRUE(f.open(QIODevice::WriteOnly));
        f.write(("Name:" + name + "\n" + body + "\n").toUtf8());
    };
    card("Boss", "Types:Legendary Creature Human");
    card("Other Legend", "Types:Legendary Creature Elf");
    card("Pal One", "Types:Legendary Creature Elf\nK:Partner");
    card("Pal Two", "Types:Legendary Creature Elf\nK:Partner");
    card("Plain Spell", "Types:Instant");
    auto cod = [](const QString &banner, const QStringList &side) {
        QString xml = "<cockatrice_deck><bannerCard>" + banner + "</bannerCard><zone name=\"main\"><card number=\"1\" "
                      "name=\"Sol Ring\"/></zone><zone name=\"side\">";
        for (const QString &n : side)
            xml += "<card number=\"1\" name=\"" + n + "\"/>";
        return (xml + "</zone></cockatrice_deck>").toUtf8();
    };
    // 1. banner in the side zone wins; the sideboard card is dropped from the deck
    Deck d = parseCodDeck(cod("Boss", {"Boss", "Other Legend", "Plain Spell"}), "a.cod", dir.path());
    EXPECT_EQ(d.commanders, QStringList{"Boss"});
    EXPECT_TRUE(d.cards.contains("Boss"));
    EXPECT_FALSE(d.cards.contains("Plain Spell"));
    EXPECT_FALSE(d.cards.contains("Other Legend"));
    // 1b. banner plus a legal Partner
    d = parseCodDeck(cod("Pal One", {"Plain Spell", "Pal Two", "Pal One"}), "b.cod", dir.path());
    EXPECT_EQ(d.commanders, (QStringList{"Pal One", "Pal Two"}));
    // 2. no usable banner: the one legal commander in the side zone
    d = parseCodDeck(cod("Not In Side", {"Plain Spell", "Boss"}), "c.cod", dir.path());
    EXPECT_EQ(d.commanders, QStringList{"Boss"});
    EXPECT_FALSE(d.cards.contains("Plain Spell"));
    // 3. undecided: no commander, side cards kept for a manual fix (a warning is printed)
    d = parseCodDeck(cod("", {"Boss", "Other Legend"}), "d.cod", dir.path());
    EXPECT_TRUE(d.commanders.isEmpty());
    EXPECT_TRUE(d.cards.contains("Other Legend"));
}

TEST(DeckAuditRank, SeedVotesAboveOneCountAsSubmitted)
{
    // Mirrors the weighting in the report: a seed deck counts 1 seed; extra votes (duplicate submissions) are submitted.
    Deck seed = parsePriorityDeck("# commander: A\n# tier: seed\n# votes: 3\n1 Sol Ring\n", "s.txt");
    ASSERT_TRUE(seed.seed);
    EXPECT_EQ(deckWeight(seed).sub, 2);
    EXPECT_EQ(deckWeight(seed).seed, 1);
    Deck plain = parsePriorityDeck("# commander: A\n# votes: 3\n1 Sol Ring\n", "p.txt");
    EXPECT_EQ(deckWeight(plain).sub, 3);
    EXPECT_EQ(deckWeight(plain).seed, 0);
    Deck lone = parsePriorityDeck("# commander: A\n# tier: seed\n1 Sol Ring\n", "l.txt");
    EXPECT_EQ(deckWeight(lone).sub, 0);
    EXPECT_EQ(deckWeight(lone).seed, 1);
}

TEST(DeckAuditParse, TierHeader)
{
    EXPECT_TRUE(parsePriorityDeck("# commander: A\n# tier: seed\n1 Sol Ring\n", "a.txt").seed);
    EXPECT_FALSE(parsePriorityDeck("# commander: A\n1 Sol Ring\n", "a.txt").seed); // default: a submission
    EXPECT_FALSE(parsePriorityDeck("# commander: A\n# tier: submitted\n1 Sol Ring\n", "a.txt").seed);
}

TEST(DeckAuditRank, SubmittedOutranksSeedLexicographically)
{
    // "rare" blocks one card in a single submitted deck; "common" blocks cards in 50 seed decks and no submitted deck.
    QMap<QString, CardResult> results;
    results["Rare Card"] = {"manual", {"rare"}, {1, 0}};
    results["Common Card"] = {"manual", {"common"}, {0, 50}};
    results["Tie A"] = {"manual", {"tie"}, {2, 1}};
    results["Tie B"] = {"manual", {"tie2"}, {2, 7}};
    Deck sub, seed;
    sub.cards["Rare Card"] = 1;
    seed.cards["Common Card"] = 1;
    const RankedReasons r = rankReasons(results, {sub, seed});
    ASSERT_EQ(r.byReason.size(), 4);
    EXPECT_EQ(r.byReason[0].first, "tie2"); // 2 submitted, 7 seed beats 2 submitted, 1 seed
    EXPECT_EQ(r.byReason[1].first, "tie");
    EXPECT_EQ(r.byReason[2].first, "rare"); // one submitted deck beats 50 seed decks
    EXPECT_EQ(r.byReason[3].first, "common");
    EXPECT_EQ(r.bySole[2].first, "rare");
    EXPECT_EQ(r.bySole[3].first, "common");
    EXPECT_EQ(r.byReason[3].second.weight.seed, 50);
    EXPECT_EQ(r.byReason[3].second.weight.sub, 0);
    EXPECT_EQ(rankCards(results), (QList<QString>{"Tie B", "Tie A", "Rare Card", "Common Card"}));
}

TEST(DeckAudit, Report)
{
    const QString folder = qEnvironmentVariable("FORGE_CARDSFOLDER");
    if (folder.isEmpty())
        GTEST_SKIP() << "FORGE_CARDSFOLDER not set";

    QString decksDir = qEnvironmentVariable("DECK_AUDIT_DECKS");
    if (decksDir.isEmpty())
        decksDir = QFileInfo(QString::fromUtf8(__FILE__)).dir().absoluteFilePath("../../docs/priority-decks");
    QList<Deck> loaded = loadDecks(decksDir, folder);
    if (const QString extra = extraDecksDir(); !extra.isEmpty())
        loaded += loadDecks(extra, folder);

    QList<Deck> decks;
    QMap<QByteArray, int> seen; // signature -> index in decks
    for (const Deck &d : loaded) {
        if (d.cards.isEmpty())
            continue;
        const QByteArray sig = deckSignature(d);
        if (!seen.contains(sig)) {
            seen.insert(sig, decks.size());
            decks << d;
        } else if (decks[seen[sig]].seed && !d.seed) {
            decks[seen[sig]] = d; // a submission of a seed deck counts as submitted
        }
    }
    ASSERT_FALSE(decks.isEmpty()) << "no decks under " << decksDir.toStdString();

    CardScriptLibrary library;
    library.index(folder);

    QMap<QString, Weight> deckCount;
    for (const Deck &d : decks)
        for (auto it = d.cards.cbegin(); it != d.cards.cend(); ++it)
            deckCount[it.key()] += deckWeight(d);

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
        res.weight = it.value();
        res.tier = tiers == QSet<QString>{"full"} ? "full" : tiers == QSet<QString>{"manual"} ? "manual" : "partial";
        res.reasons = QStringList(reasons.cbegin(), reasons.cend());
        res.reasons.sort();
        results[it.key()] = res;
    }

    int n = results.size(), slotTotal = 0;
    QMap<QString, int> tierCount, tierWeight;
    const QList<QString> byWeight = rankCards(results);
    for (const QString &c : byWeight) {
        const CardResult &r = results[c];
        slotTotal += r.weight.total();
        ++tierCount[r.tier];
        tierWeight[r.tier] += r.weight.total();
    }
    const RankedReasons ranked = rankReasons(results, decks);
    const auto &reasonStats = ranked.stats;
    const auto &byReason = ranked.byReason;
    const auto &bySole = ranked.bySole;
    int seedDecks = 0;
    for (const Deck &d : decks)
        seedDecks += d.seed;
    auto ex = [](const QStringList &l) { return l.mid(0, 3).join(", "); };

    QStringList o;
    o << QString("# Deck audit: automation of %1 priority decks (%2 submitted, %3 seed)\n")
             .arg(decks.size()).arg(decks.size() - seedDecks).arg(seedDecks);
    o << QString("Generated by `tests/rules/deck_audit_driver.cpp` (`checkSupport`) against the Forge cardsfolder. "
                 "Decks: `docs/priority-decks/*.txt`%1. Duplicate decks (same commander and card multiset) count "
                 "once; basic lands skipped. Each card is weighted by the number of decks running it (a deck's `# votes:` counts that many times), "
                 "counted separately for submitted decks and seed decks (`# tier: seed`). Everything is ranked "
                 "lexicographically: submitted weight first, seed weight only breaks ties, so a blocker in any submitted "
                 "deck outranks every blocker found only in seeds. Tier "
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
    o << "## c. Top 40 blocking reasons weighted by decks (submitted, then seed)\n";
    o << "| # | Reason | Submitted | Seed | Cards | Decks | Sole cards | Sole submitted | Sole seed | Example cards |\n"
         "|--:|---|--:|--:|--:|--:|--:|--:|--:|---|";
    for (int i = 0; i < std::min<int>(40, byReason.size()); ++i) {
        const auto &[r, s] = byReason[i];
        o << QString("| %1 | `%2` | %3 | %4 | %5 | %6 | %7 | %8 | %9 | %10 |")
                 .arg(i + 1).arg(r).arg(s.weight.sub).arg(s.weight.seed).arg(s.cards).arg(s.decks.size())
                 .arg(s.soleCards).arg(s.soleWeight.sub).arg(s.soleWeight.seed).arg(ex(s.examples));
    }
    o << "\n### Top 15 by sole-blocker weight (submitted, then seed)\n";
    o << "| # | Reason | Sole cards | Sole submitted | Sole seed | Example sole cards |\n|--:|---|--:|--:|--:|---|";
    for (int i = 0; i < std::min<int>(15, bySole.size()); ++i) {
        const auto &[r, s] = bySole[i];
        o << QString("| %1 | `%2` | %3 | %4 | %5 | %6 |").arg(i + 1).arg(r).arg(s.soleCards).arg(s.soleWeight.sub)
                 .arg(s.soleWeight.seed).arg(ex(s.soleExamples));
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
    tsv << "name\tdecks\ttier\talt_mode\tkeywords\tblocking_reasons\tsubmitted\tseed"; // decks = submitted + seed
    for (const QString &c : byWeight) // already ranked: submitted weight, then seed weight, then name
        tsv << QString("%1\t%2\t%3\t\t\t%4\t%5\t%6").arg(c).arg(results[c].weight.total()).arg(results[c].tier)
                   .arg(results[c].reasons.join(" ; ")).arg(results[c].weight.sub).arg(results[c].weight.seed);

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
