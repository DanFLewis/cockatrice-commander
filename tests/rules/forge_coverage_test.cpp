// Coverage report over a real Forge cardsfolder (docs/forge-rules.md, "Coverage tool").
// Skipped unless FORGE_CARDSFOLDER points at forge-gui/res/cardsfolder. The report goes to
// FORGE_COVERAGE_REPORT if set, else to stdout.

#include <QFile>
#include <QHash>
#include <QSet>
#include <QTextStream>
#include <algorithm>
#include <iostream>
#include <gtest/gtest.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/script_support.h>

using namespace rules;

namespace
{

QList<QPair<QString, int>> ranked(const QHash<QString, int> &counts)
{
    QList<QPair<QString, int>> list;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
        list.append({it.key(), it.value()});
    }
    std::sort(list.begin(), list.end(), [](const auto &a, const auto &b) {
        return a.second != b.second ? a.second > b.second : a.first < b.first;
    });
    return list;
}

QString percent(int part, int whole)
{
    return whole == 0 ? QStringLiteral("-") : QString::number(100.0 * part / whole, 'f', 1) + QLatin1Char('%');
}

} // namespace

TEST(ForgeCoverage, Report)
{
    const QString folder = qEnvironmentVariable("FORGE_CARDSFOLDER");
    if (folder.isEmpty()) {
        GTEST_SKIP() << "set FORGE_CARDSFOLDER to a Forge cardsfolder to run the coverage report";
    }

    CardScriptLibrary library;
    const int files = library.index(folder);
    ASSERT_GT(files, 0) << "no scripts under " << folder.toStdString();

    int faces = 0, unnamed = 0, vetoed = 0, automated = 0, fullyAutomated = 0, nothingToDo = 0;
    int abilities = 0, abilitiesSupported = 0, spells = 0, spellsSupported = 0;
    QHash<QString, int> reasons;      // each reason counted once per face
    QHash<QString, int> unknownKeys;
    struct ApiTally
    {
        int chains = 0, supported = 0;
        QHash<QString, int> reasons;
    };
    QHash<QString, ApiTally> apiTally; // chains using each API, and what blocks them
    int triggers = 0, triggersSupported = 0;
    QHash<QString, ApiTally> triggerModes; // per Mode$: trigger lines, supported ones, and what blocks them
    QHash<QString, int> triggerParams;     // trigger-param: reasons, each counted once per trigger line

    int rLines = 0, rEntersTapped = 0, rDoesntUntap = 0, rUnsupported = 0;
    int facesUnvetoedByR = 0;      // vetoed before S1 only by R: lines, no longer vetoed
    int facesStillVetoedByR = 0;   // still vetoed by an unsupported R: line
    for (const QString &path : library.paths()) {
        const auto script = library.load(path);
        for (const CardFace &face : script->faces) {
            ++faces;
            if (face.name.isEmpty() && face.copyFaceFrom.isEmpty()) {
                ++unnamed;
            }
            for (const QString &key : face.unknownKeys) {
                unknownKeys[key]++;
            }
            const FaceSupport support = checkSupport(face);
            vetoed += support.vetoed ? 1 : 0;
            bool hasUnsupportedR = false, hasSupportedR = false;
            for (const ScriptAbility &r : face.replacements) {
                ++rLines;
                switch (classifyReplacement(face, r)) {
                    case ReplacementKind::SelfEntersTapped:
                        ++rEntersTapped;
                        hasSupportedR = true;
                        break;
                    case ReplacementKind::SelfDoesntUntap:
                        ++rDoesntUntap;
                        hasSupportedR = true;
                        break;
                    default:
                        ++rUnsupported;
                        hasUnsupportedR = true;
                }
            }
            facesStillVetoedByR += hasUnsupportedR ? 1 : 0;
            // Un-vetoed: has a supported R: line and nothing else vetoes it (every veto reason from here is an R: one
            // only when it starts with "replacement:").
            bool otherVeto = false;
            for (const QString &reason : support.vetoReasons) {
                otherVeto = otherVeto || !reason.startsWith(QLatin1String("replacement:"));
            }
            facesUnvetoedByR += (hasSupportedR && !hasUnsupportedR && !otherVeto) ? 1 : 0;
            automated += support.anythingAutomated(face) ? 1 : 0;

            bool all = !support.vetoed;
            QSet<QString> seen(support.vetoReasons.cbegin(), support.vetoReasons.cend());
            for (const AbilitySupport &a : support.abilities) {
                ++abilities;
                abilitiesSupported += a.supported ? 1 : 0;
                all = all && a.supported;
                if (a.source.startsWith(QLatin1String("A:"))) {
                    const int index = a.source.mid(2).toInt();
                    if (face.abilities[index].kind == QLatin1String("SP")) {
                        ++spells;
                        spellsSupported += a.supported ? 1 : 0;
                    }
                }
                for (const QString &r : a.reasons) {
                    seen.insert(r);
                }
                if (a.source.startsWith(QLatin1String("T:"))) {
                    ++triggers;
                    triggersSupported += a.supported ? 1 : 0;
                    ApiTally &m = triggerModes[a.api];
                    ++m.chains;
                    m.supported += a.supported ? 1 : 0;
                    for (const QString &r : a.reasons) {
                        m.reasons[r]++;
                        if (r.startsWith(QLatin1String("trigger-param:"))) {
                            triggerParams[r]++;
                        }
                    }
                }
                // Per-API tally for the step 2 gate: every API the A: chain uses.
                if (a.source.startsWith(QLatin1String("A:"))) {
                    ScriptAbility link = face.abilities[a.source.mid(2).toInt()];
                    for (int depth = 0; link.isValid() && depth <= 16; ++depth) {
                        ApiTally &t = apiTally[link.api];
                        ++t.chains;
                        t.supported += a.supported ? 1 : 0;
                        if (!a.supported && a.reasons.isEmpty()) {
                            t.reasons[QStringLiteral("face vetoed")]++;
                        }
                        for (const QString &r : a.reasons) {
                            t.reasons[r]++;
                        }
                        const QString sub = link.param(QStringLiteral("SubAbility"));
                        if (sub.isEmpty() || !face.svars.contains(sub)) {
                            break;
                        }
                        link = ScriptAbility::parse(face.svars.value(sub));
                    }
                }
            }
            if (support.abilities.isEmpty() && face.statics.isEmpty() && face.replacements.isEmpty()) {
                ++nothingToDo; // vanilla, or keywords only
            } else if (all) {
                ++fullyAutomated;
            }
            for (const QString &r : seen) {
                reasons[r]++;
            }
        }
    }

    QString out;
    QTextStream s(&out);
    s << "Forge coverage: " << files << " files, " << faces << " faces (" << unnamed << " without a name)\n";
    s << "Faces with anything automated: " << automated << " (" << percent(automated, faces) << ")\n";
    s << "Faces with no abilities, statics or replacements: " << nothingToDo << " ("
      << percent(nothingToDo, faces) << ")\n";
    s << "Faces with abilities, all automated: " << fullyAutomated << " (" << percent(fullyAutomated, faces) << ")\n";
    s << "Faces vetoed by a static or replacement: " << vetoed << " (" << percent(vetoed, faces) << ")\n";
    s << "Replacements (R: lines): " << rLines << " total, " << rEntersTapped << " self enters tapped, " << rDoesntUntap
      << " self doesn't untap, " << rUnsupported << " unsupported (conditional, global and the rest)\n";
    s << "Faces un-vetoed by supported replacements: " << facesUnvetoedByR << "; faces still vetoed by an R: line: "
      << facesStillVetoedByR << "\n";
    s << "Abilities supported: " << abilitiesSupported << " / " << abilities << " ("
      << percent(abilitiesSupported, abilities) << ")\n";
    s << "Spell abilities (SP$) supported: " << spellsSupported << " / " << spells << " ("
      << percent(spellsSupported, spells) << ")\n";
    s << "(Upper bound: ValidTgts$ values are not checked yet; ValidCards$ is.)\n";
    s << "\nWhitelisted APIs (A: chains that use them; supported; top blockers):\n";
    for (const char *api : {"Draw", "GainLife", "LoseLife", "DestroyAll", "Destroy", "ChangeZone", "DealDamage"}) {
        const ApiTally t = apiTally.value(QString::fromLatin1(api));
        s << "  " << api << ": " << t.supported << " / " << t.chains << " (" << percent(t.supported, t.chains) << ")";
        const auto top = ranked(t.reasons);
        for (int i = 0; i < std::min<qsizetype>(top.size(), 3); ++i) {
            s << (i == 0 ? "  -- " : ", ") << top[i].first << " " << top[i].second;
        }
        s << "\n";
    }
    s << "\nTriggers (T: lines; offered to the controller as stack tokens): " << triggersSupported << " / " << triggers
      << " supported (" << percent(triggersSupported, triggers) << ")\n";
    {
        QList<std::pair<QString, int>> modes;
        for (auto it = triggerModes.cbegin(); it != triggerModes.cend(); ++it) {
            modes.append({it.key(), it.value().chains});
        }
        std::sort(modes.begin(), modes.end(), [](const auto &x, const auto &y) { return x.second > y.second; });
        for (int i = 0; i < std::min<qsizetype>(modes.size(), 8); ++i) {
            const ApiTally &m = triggerModes[modes[i].first];
            s << "  " << modes[i].first << ": " << m.supported << " / " << m.chains << "\n";
        }
    }
    s << "Top trigger-param blockers:\n";
    const auto topParams = ranked(triggerParams);
    for (int i = 0; i < std::min<qsizetype>(topParams.size(), 6); ++i) {
        s << "  " << topParams[i].second << "\t" << topParams[i].first << "\n";
    }
    s << "\nBlocking reasons, by number of faces they appear on:\n";
    const auto list = ranked(reasons);
    for (int i = 0; i < std::min<qsizetype>(list.size(), 80); ++i) {
        s << "  " << list[i].second << "\t" << list[i].first << "\n";
    }
    s << "\nUnknown line keys:\n";
    for (const auto &[key, count] : ranked(unknownKeys)) {
        s << "  " << count << "\t" << key << "\n";
    }

    const QString reportPath = qEnvironmentVariable("FORGE_COVERAGE_REPORT");
    if (reportPath.isEmpty()) {
        std::cout << out.toStdString();
    } else {
        QFile file(reportPath);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Text));
        file.write(out.toUtf8());
    }
    EXPECT_EQ(unnamed, 0);
}
