#include "server_keyword_statics.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"
#include "server_rules_support.h"

#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/keyword_grant.h>
#include <libcockatrice/utility/zone_names.h>

GrantedKeywords grantedKeywordsOf(Server_Game *game, const rules::CardScriptLibrary &library, const Server_Card *card)
{
    GrantedKeywords result;
    if (!game || !card || card->getFaceDown()) {
        return result;
    }
    for (const Server_Player *player : serverrules::livePlayers(game)) {
        const Server_CardZone *table = player->getZones().value(ZoneNames::TABLE);
        if (!table) {
            continue;
        }
        for (const Server_Card *source : table->getCards()) {
            const rules::CardFace *face = source->getFaceDown() ? nullptr : serverrules::faceOf(library, source);
            if (!face) {
                continue;
            }
            const bool youControl = card->getZone() && card->getZone()->getPlayer() == player;
            for (const rules::ScriptAbility &ability : face->statics) {
                const rules::KeywordGrant grant = rules::KeywordGrant::parse(ability);
                if (!grant.present) {
                    continue;
                }
                if (!grant.supported()) {
                    result.unknown = true;
                    continue;
                }
                const rules::CardFacts facts =
                    serverrules::factsOf(library, card, youControl, source == card, source->getParentCard() == card);
                const rules::Match match = grant.affected.matches(facts);
                if (match == rules::Match::Unknown) {
                    result.unknown = true;
                } else if (match == rules::Match::Yes) {
                    for (const QString &keyword : grant.keywords) {
                        if (!result.keywords.contains(keyword)) {
                            result.keywords.append(keyword);
                        }
                    }
                }
            }
        }
    }
    return result;
}
