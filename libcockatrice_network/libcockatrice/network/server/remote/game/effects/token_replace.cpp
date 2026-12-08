#include "token_replace.h"

#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/parsed_specs.h>
#include <libcockatrice/rules/replacement_spec.h>
#include <libcockatrice/utility/zone_names.h>

namespace effectsupport
{

bool replacedTokenCount(const rules::CardScriptLibrary &library,
                        const QList<Server_Player *> &players,
                        const Server_Player *owner,
                        const rules::CardFacts &facts,
                        int count,
                        int *out,
                        QString *reason,
                        bool allowAddToken)
{
    *out = count;
    if (count <= 0) {
        return true;
    }
    for (Server_Player *p : players) {
        Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
        for (const Server_Card *holder : table ? table->getCards() : QList<Server_Card *>()) {
            const rules::CardFace *face = holder->getFaceDown() ? nullptr : serverrules::faceOf(library, holder);
            for (const rules::ScriptAbility &r : face ? face->replacements : QList<rules::ScriptAbility>()) {
                const rules::ReplacementSpec spec = rules::cachedReplacementSpec(*face, r);
                if (spec.kind != rules::ReplacementSpec::TokenAmountLine) {
                    continue;
                }
                // The line's `YouCtrl` is its holder's controller: the token is read as that player sees it.
                rules::CardFacts seen = facts;
                seen.youControl = owner == p;
                if (spec.tokenAmount.playerYou && owner != p) {
                    continue;
                }
                switch (spec.tokenAmount.validToken.matches(seen)) {
                    case rules::Match::Yes:
                        if (!spec.tokenAmount.addScript.isEmpty() && !allowAddToken) {
                            if (reason) {
                                *reason = QStringLiteral("%1 adds a token to this one; create them by hand")
                                              .arg(holder->getName());
                            }
                            return false;
                        }
                        *out *= spec.tokenAmount.factor;
                        break;
                    case rules::Match::Unknown:
                        if (reason) {
                            *reason = QStringLiteral("%1 may change how many tokens are created; create them by hand")
                                          .arg(holder->getName());
                        }
                        return false;
                    case rules::Match::No:
                        break;
                }
            }
        }
    }
    return true;
}

QString applyTokenReplacements(const rules::CardScriptLibrary &library,
                               const QList<Server_Player *> &players,
                               const Server_Player *owner,
                               TokenPlan &plan)
{
    int before = plan.total;
    for (const auto &batch : plan.tokens) {
        before -= batch.second;
    }
    int total = before;
    bool scaledAny = false;
    for (auto &batch : plan.tokens) {
        const rules::CardFacts facts = plannedTokenFacts(library, batch.first, true, plan.tapped);
        int scaled = batch.second;
        QString reason;
        if (!replacedTokenCount(library, players, owner, facts, batch.second, &scaled, &reason, true)) {
            return reason;
        }
        scaledAny = scaledAny || scaled != batch.second;
        batch.second = scaled;
        total += scaled;
        if (total > MAX_TOKENS_PER_RESOLVE) {
            return QStringLiteral("this spell would create more than %1 tokens; create them by hand")
                .arg(MAX_TOKENS_PER_RESOLVE);
        }
    }
    // AddToken lines: one extra batch for each line whose selector matches a token of this event. MTG 616.1: when
    // another token replacement also applies (a multiplier, a second AddToken line, or a multiplier that would apply
    // to the added token), the creating player picks the order and the count depends on it, so those stay manual.
    QList<QPair<QString, int>> extras;
    for (Server_Player *p : players) {
        Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
        for (const Server_Card *holder : table ? table->getCards() : QList<Server_Card *>()) {
            const rules::CardFace *face = holder->getFaceDown() ? nullptr : serverrules::faceOf(library, holder);
            for (const rules::ScriptAbility &r : face ? face->replacements : QList<rules::ScriptAbility>()) {
                const rules::ReplacementSpec spec = rules::cachedReplacementSpec(*face, r);
                if (spec.kind != rules::ReplacementSpec::TokenAmountLine || spec.tokenAmount.addScript.isEmpty() ||
                    (spec.tokenAmount.playerYou && owner != p)) {
                    continue;
                }
                bool matched = false;
                int matchedCount = 0; // `Amount$` omitted: "that many" of the matching tokens
                for (const auto &batch : plan.tokens) {
                    rules::CardFacts seen = plannedTokenFacts(library, batch.first, true, plan.tapped);
                    seen.youControl = owner == p;
                    const rules::Match m = spec.tokenAmount.validToken.matches(seen);
                    if (m == rules::Match::Unknown) {
                        return QStringLiteral("%1 may add a token to this one; create them by hand")
                            .arg(holder->getName());
                    }
                    if (m == rules::Match::Yes) {
                        matched = true;
                        matchedCount += batch.second;
                    }
                }
                if (!matched) {
                    continue;
                }
                if (scaledAny || !extras.isEmpty()) {
                    return QStringLiteral("%1 and another token replacement apply; choose their order and create the "
                                          "tokens by hand")
                        .arg(holder->getName());
                }
                if (!library.findToken(spec.tokenAmount.addScript)) {
                    return QStringLiteral("%1 adds a token the server has no script for; create them by hand")
                        .arg(holder->getName());
                }
                // The added token takes none of this link's options (enters tapped, attacking, at end of turn,
                // remembered, P/T).
                if (plan.tapped || plan.attacking != rules::TokenEffect::Attacking::None ||
                    plan.atEot != rules::TokenEffect::EndStep::None || plan.rememberTokens || !plan.pt.isEmpty()) {
                    return QStringLiteral(
                               "%1 adds a token to tokens that enter with special instructions; create them by hand")
                        .arg(holder->getName());
                }
                int added = 1;
                QString addReason;
                if (!replacedTokenCount(library, players, owner,
                                        plannedTokenFacts(library, spec.tokenAmount.addScript, true, false), 1, &added,
                                        &addReason, true) ||
                    added != 1) {
                    return QStringLiteral("%1 and another token replacement apply; choose their order and create the "
                                          "tokens by hand")
                        .arg(holder->getName());
                }
                const int amount = spec.tokenAmount.addAmount > 0 ? spec.tokenAmount.addAmount : matchedCount;
                extras.append({spec.tokenAmount.addScript, amount});
                total += amount;
            }
        }
    }
    if (total > MAX_TOKENS_PER_RESOLVE) {
        return QStringLiteral("this spell would create more than %1 tokens; create them by hand")
            .arg(MAX_TOKENS_PER_RESOLVE);
    }
    plan.tokens.append(extras);
    plan.total = total;
    return {};
}

} // namespace effectsupport
