#include "server_rules_capabilities.h"

#include <QSet>
#include <QStringList>
#include <libcockatrice/protocol/pb/response_card_support.pb.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/script_support.h>

namespace serverrules
{

quint64 rulesCapabilities(const rules::CardScriptLibrary *library, bool automateCardEffects)
{
    quint64 mask = capabilityBit(CapActiveFace) | capabilityBit(CapCombatModel) | capabilityBit(CapStackOrder) |
                       capabilityBit(CapNamedCounters);
    const bool scripts = library && library->size() > 0;
    if (scripts) {
        mask |= capabilityBit(CapForgeScriptsLoaded) | capabilityBit(CapCardSupportQuery);
    }
    if (scripts && automateCardEffects) {
        mask |= capabilityBit(CapValidTargets) | capabilityBit(CapPromptProtocol) | capabilityBit(CapCreatureDamage) |
                capabilityBit(CapManaCosts);
    }
    return mask;
}

namespace
{

struct FaceVerdict
{
    Response_CardSupport::SupportStatus status = Response_CardSupport::MANUAL;
    QStringList reasons;
    int automated = 0;
    int total = 0;
};

FaceVerdict judge(const rules::CardFace &face)
{
    const rules::FaceSupport support = rules::checkSupport(face);
    FaceVerdict v;
    v.reasons = support.vetoReasons;
    for (const rules::AbilitySupport &a : support.abilities) {
        ++v.total;
        if (a.supported) {
            ++v.automated;
        } else {
            v.reasons += a.reasons;
        }
    }
    if (support.vetoed) {
        v.status = Response_CardSupport::MANUAL;
    } else if (v.total == 0) {
        v.status = Response_CardSupport::AUTOMATED; // nothing on the face for the server to run
    } else if (v.automated == v.total) {
        v.status = Response_CardSupport::AUTOMATED;
    } else if (support.anythingAutomated(face)) {
        v.status = Response_CardSupport::PARTIAL;
    } else {
        v.status = Response_CardSupport::MANUAL;
    }
    return v;
}

/// Higher is less automated.
int rank(Response_CardSupport::SupportStatus s)
{
    switch (s) {
        case Response_CardSupport::AUTOMATED:
            return 0;
        case Response_CardSupport::PARTIAL:
            return 1;
        default:
            return 2;
    }
}

} // namespace

bool faceFullyAutomated(const rules::CardFace &face)
{
    return judge(face).status == Response_CardSupport::AUTOMATED;
}

bool describeCardSupport(const rules::CardScriptLibrary *library,
                         const QString &cardName,
                         const QString &faceName,
                         Response_CardSupport &out)
{
    out.set_status(Response_CardSupport::NO_SCRIPT);
    if (!library) {
        out.set_summary("this server has no card scripts");
        return true;
    }
    const rules::CardScriptLibrary::Lookup lookup = library->find(cardName);
    if (!lookup) {
        out.set_summary("no card script for this card");
        return true;
    }
    const rules::CardScript &script = *lookup.script;

    QList<int> faces;
    if (!faceName.isEmpty()) {
        const int index = script.faceIndex(faceName);
        if (index < 0) {
            out.set_summary("this card has no face with that name");
            return false;
        }
        faces.append(index);
    } else if (lookup.face >= 0) {
        faces.append(lookup.face);
    } else {
        for (int i = 0; i < script.faces.size(); ++i) {
            faces.append(i);
        }
    }

    FaceVerdict combined;
    combined.status = Response_CardSupport::AUTOMATED;
    QSet<QString> seen;
    for (int index : faces) {
        const rules::CardFace &face = script.faces[index];
        const FaceVerdict v = judge(face);
        if (rank(v.status) > rank(combined.status)) {
            combined.status = v.status;
        }
        combined.automated += v.automated;
        combined.total += v.total;
        for (const QString &reason : v.reasons) {
            if (!seen.contains(reason)) {
                seen.insert(reason);
                combined.reasons.append(reason);
            }
        }
        out.add_face_names(face.name.toStdString());
    }
    out.set_status(combined.status);
    for (const QString &reason : combined.reasons) {
        if (out.reasons_size() < 64) {
            out.add_reasons(reason.toStdString());
        }
    }
    QString summary;
    switch (combined.status) {
        case Response_CardSupport::AUTOMATED:
            summary = combined.total == 0 ? QStringLiteral("nothing on this card needs automating")
                                          : QStringLiteral("all %1 abilities are automated").arg(combined.total);
            break;
        case Response_CardSupport::PARTIAL:
            summary = QStringLiteral("%1 of %2 abilities are automated").arg(combined.automated).arg(combined.total);
            break;
        default:
            summary = QStringLiteral("resolved by hand");
            break;
    }
    out.set_summary(summary.toStdString());
    return true;
}

} // namespace serverrules
