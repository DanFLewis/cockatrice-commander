#include "server_keyword_statics.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_effect_statics.h"
#include "server_combat.h"
#include "server_game.h"
#include "server_player.h"
#include "server_rules_support.h"

#include <optional>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/keyword_grant.h>
#include <libcockatrice/rules/valid_selector.h>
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
            const rules::CardFace *face =
                (source->getFaceDown() || !serverrules::exists(source)) ? nullptr : serverrules::faceOf(library, source);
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

TargetKeywordVerdict targetKeywordVerdict(const rules::CardScriptLibrary &library,
                                          const Server_Card *card,
                                          const Server_Player *controller,
                                          const Server_Player *caster,
                                          const Server_Card *targeting,
                                          QString &reason)
{
    const QStringList keywords = combatKeywordsOf(library, card);
    const bool opponent = controller != caster;
    bool unknown = false;
    for (const QString &keyword : keywords) {
        const QString name = keyword.section(QLatin1Char(':'), 0, 0).trimmed();
        if (name == QLatin1String("Shroud")) {
            reason = QStringLiteral("%1 has Shroud and can't be targeted").arg(card->getName());
            return TargetKeywordVerdict::Blocked;
        }
        if (name == QLatin1String("Hexproof")) {
            if (!opponent) {
                continue;
            }
            const QString quality = keyword.section(QLatin1Char(':'), 1, 1).trimmed();
            if (quality.isEmpty()) {
                reason = QStringLiteral("%1 has Hexproof and can't be targeted by an opponent").arg(card->getName());
                return TargetKeywordVerdict::Blocked;
            }
            const rules::ValidSelector selector = rules::ValidSelector::parse(quality);
            rules::Match match = rules::Match::Unknown;
            if (selector.isSupported() && targeting) {
                match = selector.matches(serverrules::factsOf(library, targeting, false));
            }
            if (match == rules::Match::Yes) {
                reason = QStringLiteral("%1 has %2 and can't be targeted by %3")
                             .arg(card->getName(), keyword.section(QLatin1Char(':'), 0, 0) + QStringLiteral(" from ") +
                                                       keyword.section(QLatin1Char(':'), 2, 2),
                                  targeting->getName());
                return TargetKeywordVerdict::Blocked;
            }
            if (match == rules::Match::Unknown) {
                reason = QStringLiteral("%1 has %2; whether it can be targeted is not checked (resolve it by hand)")
                             .arg(card->getName(), keyword);
                unknown = true;
            }
        } else if (name.startsWith(QLatin1String("Protection"))) {
            reason = QStringLiteral("%1 has %2; resolve it by hand").arg(card->getName(), name);
            unknown = true;
        }
    }
    return unknown ? TargetKeywordVerdict::Unknown : TargetKeywordVerdict::Allowed;
}
