#include "server_keyword_statics.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_effect_statics.h"
#include "server_game.h"
#include "server_player.h"
#include "server_rules_support.h"

#include <optional>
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
    const QList<Server_Player *> players = serverrules::livePlayers(game);
    std::optional<bool> typesMutable; // only worked out when a gated grant needs a board
    // The statics of every face-up permanent, then those of each Effect that lasts until end of turn (FX-S1).
    struct Holder
    {
        const Server_Player *player;
        const Server_Card *source;
        const rules::CardFace *face;
        QList<rules::ScriptAbility> statics;
        const serverrules::EffectStaticSource *effect = nullptr; ///< FX-S4: what `IsRemembered` reads
    };
    QList<Holder> holders;
    for (const Server_Player *player : players) {
        const Server_CardZone *table = player->getZones().value(ZoneNames::TABLE);
        if (!table) {
            continue;
        }
        for (const Server_Card *source : table->getCards()) {
            const rules::CardFace *face = source->getFaceDown() ? nullptr : serverrules::faceOf(library, source);
            if (face) {
                holders.append({player, source, face, face->statics});
            }
        }
    }
    const QList<serverrules::EffectStaticSource> effectSources = serverrules::effectStaticSources(game, library);
    for (const serverrules::EffectStaticSource &effect : effectSources) {
        holders.append({effect.controller, effect.card, effect.face, {effect.ability}, &effect});
    }
    {
        for (const Holder &holder : holders) {
            const Server_Player *player = holder.player;
            const Server_Card *source = holder.source;
            const rules::CardFace *face = holder.face;
            const bool youControl = card->getZone() && card->getZone()->getPlayer() == player;
            std::optional<rules::BoardView> board;
            for (const rules::ScriptAbility &ability : holder.statics) {
                const rules::KeywordGrant grant = rules::KeywordGrant::parse(ability, face->svars);
                if (!grant.present) {
                    continue;
                }
                if (!grant.supported()) {
                    result.unknown = true;
                    continue;
                }
                if (grant.condition.conditional) {
                    // Read from the board on every call: a gate that fails grants nothing, one that can't be
                    // decided leaves the list incomplete.
                    if (!board) {
                        if (!typesMutable) {
                            typesMutable = serverrules::anyTypeChangingStatic(players, library);
                        }
                        board = serverrules::buildBoard(players, library, player, source, *typesMutable);
                    }
                    const rules::Match gate = grant.condition.evaluate(grant.condition.measure(*board, face->svars));
                    if (gate == rules::Match::Unknown) {
                        result.unknown = true;
                    }
                    if (gate != rules::Match::Yes) {
                        continue;
                    }
                }
                rules::CardFacts facts =
                    serverrules::factsOf(library, card, youControl, source == card, source->getParentCard() == card, source);
                if (holder.effect) {
                    serverrules::markRemembered(facts, *holder.effect, card);
                }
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
