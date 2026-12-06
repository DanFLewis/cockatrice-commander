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
                        QString *reason)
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
                switch (spec.tokenAmount.validToken.matches(seen)) {
                    case rules::Match::Yes:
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
    for (auto &batch : plan.tokens) {
        const rules::CardFacts facts = plannedTokenFacts(library, batch.first, true, plan.tapped);
        int scaled = batch.second;
        QString reason;
        if (!replacedTokenCount(library, players, owner, facts, batch.second, &scaled, &reason)) {
            return reason;
        }
        batch.second = scaled;
        total += scaled;
        if (total > MAX_TOKENS_PER_RESOLVE) {
            return QStringLiteral("this spell would create more than %1 tokens; create them by hand")
                .arg(MAX_TOKENS_PER_RESOLVE);
        }
    }
    plan.total = total;
    return {};
}

} // namespace effectsupport
