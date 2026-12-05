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
        // Hidden zones index by position, not id, so look at ids explicitly.
        for (Server_Card *card : zone->getCards()) {
            if (card->getId() == cardId) {
                return card;
            }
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
        for (const QString &name : entry.statics) {
            if (!face || !face->svars.contains(name)) {
                continue;
            }
            const rules::ScriptAbility ability = rules::ScriptAbility::parse(face->svars.value(name));
            if (!ability.isValid() || ability.kind != QLatin1String("Mode")) {
                continue;
            }
            QString what = ability.param(QStringLiteral("Description")).trimmed();
            if (what.isEmpty()) {
                what = ability.api;
            }
            sources.append({controller, card, face, ability, QStringLiteral("%1: %2").arg(card->getName(), what)});
        }
    }
    return sources;
}

QList<EffectReplacementSource> effectReplacementSources(Server_Game *game, const rules::CardScriptLibrary &library)
{
    QList<EffectReplacementSource> sources;
    for (const EffectStatic &entry : game->getEffectStatics()) {
        if (entry.replacements.isEmpty()) {
            continue;
        }
        auto *controller = qobject_cast<Server_Player *>(game->getPlayers().value(entry.controllerId, nullptr));
        const Server_Card *card = findCardInAnyZone(game, entry.sourcePlayerId, entry.sourceCardId);
        if (!controller || controller->getConceded() || !card) {
            continue;
        }
        const rules::CardFace *face = faceOf(library, card);
        EffectReplacementSource source{controller, card, face, {}};
        for (const QString &name : entry.replacements) {
            const rules::ScriptAbility line = face ? rules::ScriptAbility::parse(face->svars.value(name)) : rules::ScriptAbility();
            if (line.isValid()) {
                source.lines.append(line);
            }
        }
        if (face && source.lines.size() == entry.replacements.size()) {
            sources.append(source);
        }
    }
    return sources;
}

QList<EffectTriggerSource> effectTriggerSources(Server_Game *game, const rules::CardScriptLibrary &library)
{
    QList<EffectTriggerSource> sources;
    for (const EffectStatic &entry : game->getEffectStatics()) {
        if (entry.triggers.isEmpty()) {
            continue;
        }
        auto *controller = qobject_cast<Server_Player *>(game->getPlayers().value(entry.controllerId, nullptr));
        Server_Card *card = findCardInAnyZone(game, entry.sourcePlayerId, entry.sourceCardId);
        if (!controller || controller->getConceded() || !card) {
            continue;
        }
        const rules::CardFace *face = faceOf(library, card);
        bool complete = face != nullptr;
        for (const QString &name : entry.triggers) {
            complete = complete && face->svars.contains(name);
        }
        if (complete) {
            sources.append({entry.id, controller, card, face, entry.triggers, entry.permanent});
        }
    }
    return sources;
}

QStringList effectDescriptions(Server_Game *game, const rules::CardScriptLibrary &library)
{
    QStringList lines;
    for (const EffectStaticSource &source : effectStaticSources(game, library)) {
        lines.append(source.description);
    }
    for (const EffectReplacementSource &source : effectReplacementSources(game, library)) {
        for (const rules::ScriptAbility &line : source.lines) {
            QString what = line.param(QStringLiteral("Description")).trimmed();
            what.replace(QLatin1String("CARDNAME"), source.card->getName());
            lines.append(QStringLiteral("%1: %2").arg(source.card->getName(), what.isEmpty() ? QStringLiteral("replacement effect") : what));
        }
    }
    for (const EffectTriggerSource &source : effectTriggerSources(game, library)) {
        QString what = rules::ScriptAbility::parse(source.face->svars.value(source.triggers.value(0)))
                           .param(QStringLiteral("TriggerDescription"))
                           .trimmed();
        what.replace(QLatin1String("CARDNAME"), source.card->getName());
        if (what.isEmpty()) {
            what = source.permanent ? QStringLiteral("emblem") : QStringLiteral("trigger until end of turn");
        }
        lines.append(QStringLiteral("%1: %2").arg(source.card->getName(), what));
    }
    return lines;
}

} // namespace serverrules
