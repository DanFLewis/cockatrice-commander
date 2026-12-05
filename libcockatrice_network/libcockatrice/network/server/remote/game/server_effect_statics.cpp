#include "server_effect_statics.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"
#include "server_rules_support.h"

#include <libcockatrice/rules/card_script_library.h>

namespace serverrules
{

Server_Card *findCardInAnyZone(Server_Game *game, int playerId, int cardId)
{
    auto *player = qobject_cast<Server_Player *>(game->getPlayers().value(playerId, nullptr));
    if (!player || player->getConceded()) {
        return nullptr;
    }
    for (Server_CardZone *zone : player->getZones()) {
        if (Server_Card *card = zone->getCard(cardId)) {
            return card;
        }
    }
    return nullptr;
}

QList<EffectStaticSource> effectStaticSources(Server_Game *game, const rules::CardScriptLibrary &library)
{
    QList<EffectStaticSource> sources;
    for (const EffectStatic &entry : game->getEffectStatics()) {
        auto *controller = qobject_cast<Server_Player *>(game->getPlayers().value(entry.controllerId, nullptr));
        const Server_Card *card = findCardInAnyZone(game, entry.sourcePlayerId, entry.sourceCardId);
        if (!controller || controller->getConceded() || !card) {
            continue;
        }
        const rules::CardFace *face = faceOf(library, card);
        if (!face || !face->svars.contains(entry.svar)) {
            continue;
        }
        const rules::ScriptAbility ability = rules::ScriptAbility::parse(face->svars.value(entry.svar));
        if (!ability.isValid()) {
            continue;
        }
        QString what = ability.param(QStringLiteral("Description")).trimmed();
        if (what.isEmpty()) {
            what = ability.api;
        }
        sources.append({controller, card, face, ability, QStringLiteral("%1: %2").arg(card->getName(), what)});
    }
    return sources;
}

} // namespace serverrules
