#include "server_sba.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"
#include "server_rules_support.h"

#include <QMap>
#include <algorithm>
#include <utility>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/rules/valid_selector.h>
#include <libcockatrice/utility/zone_names.h>

namespace
{

/// Face-up cards on @p player's battlefield.
QList<const Server_Card *> faceUpPermanents(const Server_Player *player)
{
    QList<const Server_Card *> cards;
    if (const Server_CardZone *table = player->getZones().value(ZoneNames::TABLE)) {
        for (const Server_Card *card : table->getCards()) {
            if (!card->getFaceDown()) {
                cards.append(card);
            }
        }
    }
    return cards;
}

/// True when any face-up permanent has a static of mode @p mode, or (with @p typeChanging) one that changes types.
bool anyStatic(const QList<Server_Player *> &players,
               const rules::CardScriptLibrary &library,
               const QString &mode,
               bool typeChanging)
{
    for (const Server_Player *player : players) {
        for (const Server_Card *card : faceUpPermanents(player)) {
            const rules::CardFace *face = serverrules::faceOf(library, card);
            if (!face) {
                continue;
            }
            for (const rules::ScriptAbility &ability : face->statics) {
                if (typeChanging ? rules::changesTypes(ability) : ability.api == mode) {
                    return true;
                }
            }
        }
    }
    return false;
}

/// An Aura whose `K:Enchant` names a player (Curses): the table has nothing to attach it to.
bool enchantsPlayer(const rules::CardFace &face)
{
    for (const QString &keyword : face.keywords) {
        const QString trimmed = keyword.trimmed();
        if (trimmed.startsWith(QLatin1String("Enchant:"), Qt::CaseInsensitive) ||
            trimmed.startsWith(QLatin1String("Enchant "), Qt::CaseInsensitive)) {
            const QString restriction = trimmed.mid(8);
            if (restriction.contains(QLatin1String("Player"), Qt::CaseInsensitive) ||
                restriction.contains(QLatin1String("Opponent"), Qt::CaseInsensitive)) {
                return true;
            }
        }
    }
    return false;
}

QString cardLabel(const Server_Card *card)
{
    return card->getName();
}

} // namespace

QList<SbaFinding> computeAdvisorySbas(Server_Game *game, const rules::CardScriptLibrary &library)
{
    QList<SbaFinding> findings;
    if (!game) {
        return findings;
    }
    const QList<Server_Player *> players = serverrules::livePlayers(game);
    const bool typesMutable = anyStatic(players, library, {}, true);
    const bool legendRuleOff = anyStatic(players, library, QStringLiteral("IgnoreLegendRule"), false);

    auto add = [&findings](SbaFinding finding) {
        if (!findings.contains(finding)) {
            findings.append(std::move(finding));
        }
    };

    for (const Server_Player *player : players) {
        const int playerId = player->getPlayerId();
        const QList<const Server_Card *> cards = faceUpPermanents(player);

        // Legend rule: group this player's face-up Legendary permanents by name, keeping table order.
        if (!typesMutable && !legendRuleOff) {
            QStringList names;
            QMap<QString, QList<int>> byName;
            for (const Server_Card *card : cards) {
                const rules::CardFace *face = serverrules::faceOf(library, card);
                if (!face || !face->types.split(QLatin1Char(' '), Qt::SkipEmptyParts).contains(QStringLiteral("Legendary"))) {
                    continue;
                }
                const QString name = face->name.isEmpty() ? card->getName() : face->name;
                if (!byName.contains(name)) {
                    names.append(name);
                }
                byName[name].append(card->getId());
            }
            for (const QString &name : names) {
                const QList<int> ids = byName.value(name);
                if (ids.size() >= 2) {
                    add({SbaFinding::LegendRule, playerId, ids, 0,
                         QStringLiteral("legend rule: %1 permanents named %2; keep one").arg(ids.size()).arg(name)});
                }
            }
        }

        for (const Server_Card *card : cards) {
            const rules::CardFacts facts = serverrules::factsOf(library, card, true);

            // Zero toughness, from the P/T the statics recompute (or a player) last set.
            if (!typesMutable && facts.types.contains(QStringLiteral("Creature"))) {
                int power = 0;
                int toughness = 0;
                if (rules::parsePT(card->getPT(), power, toughness) && toughness <= 0) {
                    add({SbaFinding::ZeroToughness, playerId, {card->getId()}, 0,
                         QStringLiteral("%1 has toughness %2").arg(cardLabel(card)).arg(toughness)});
                }
            }

            // Unattached Aura.
            if (!typesMutable && !card->getParentCard()) {
                const rules::CardFace *face = serverrules::faceOf(library, card);
                if (face && facts.types.contains(QStringLiteral("Aura")) && !enchantsPlayer(*face)) {
                    add({SbaFinding::UnattachedAura, playerId, {card->getId()}, 0,
                         QStringLiteral("%1 is not attached to anything").arg(cardLabel(card))});
                }
            }

            // +1/+1 and -1/-1 counters cancel in pairs. Only counters registered by name count.
            int plus = 0;
            int minus = 0;
            for (auto it = card->getCounters().cbegin(); it != card->getCounters().cend(); ++it) {
                const QString type = card->getCounterType(it.key());
                if (type == QLatin1String("+1/+1")) {
                    plus += it.value();
                } else if (type == QLatin1String("-1/-1")) {
                    minus += it.value();
                }
            }
            const int cancel = std::min(plus, minus);
            if (cancel > 0) {
                add({SbaFinding::CounterCancel, playerId, {card->getId()}, cancel,
                     QStringLiteral("%1: remove %2 +1/+1 and %2 -1/-1 counters").arg(cardLabel(card)).arg(cancel)});
            }
        }
    }

    if (findings.size() > SBA_FINDING_CAP) {
        const int more = static_cast<int>(findings.size()) - SBA_FINDING_CAP;
        findings = findings.mid(0, SBA_FINDING_CAP);
        findings.append({SbaFinding::More, -1, {}, more, QStringLiteral("%1 more").arg(more)});
    }
    return findings;
}
