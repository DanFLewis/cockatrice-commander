#include "server_mana.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_counter.h"
#include "server_game.h"
#include "server_player.h"
#include "server_response_containers.h"
#include "server_rules_support.h"

#include <QSet>
#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/protocol/pb/event_set_counter.pb.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/mana_ability.h>
#include <libcockatrice/utility/zone_names.h>

namespace
{
QString counterNameFor(QChar letter)
{
    switch (letter.toLatin1()) {
        case 'W':
            return QStringLiteral("w");
        case 'U':
            return QStringLiteral("u");
        case 'B':
            return QStringLiteral("b");
        case 'R':
            return QStringLiteral("r");
        case 'G':
            return QStringLiteral("g");
        case 'C':
            return QStringLiteral("x");
        default:
            return {};
    }
}

/// A face-up permanent whose statics can change what a land taps for (Blood Moon, Urborg, Chromatic Lantern ...).
/// The server does not compute those, so it refuses to guess while one is out.
QString manaChangingPermanent(Server_Game *game, const rules::CardScriptLibrary &library)
{
    static const QStringList typeChanging = {QStringLiteral("AddType"),         QStringLiteral("RemoveType"),
                                             QStringLiteral("SetType"),         QStringLiteral("RemoveLandTypes"),
                                             QStringLiteral("RemoveAllAbilities"), QStringLiteral("AddAbility")};
    for (Server_Player *other : serverrules::livePlayers(game)) {
        Server_CardZone *table = other->getZones().value(ZoneNames::TABLE, nullptr);
        if (!table) {
            continue;
        }
        for (const Server_Card *card : table->getCards()) {
            if (card->getFaceDown()) {
                continue;
            }
            const rules::CardFace *face = serverrules::faceOf(library, card);
            if (!face) {
                continue;
            }
            for (const rules::ScriptAbility &s : face->statics) {
                bool changes = s.api == QLatin1String("ManaConvert");
                if (s.api == QLatin1String("Continuous") &&
                    s.param(QStringLiteral("Affected")).contains(QLatin1String("Land"))) {
                    for (const QString &key : typeChanging) {
                        changes = changes || s.has(key);
                    }
                }
                if (changes) {
                    return card->getName();
                }
            }
        }
    }
    return {};
}

ManaTapResult refused(const QString &reason, bool unsupported = false)
{
    ManaTapResult r;
    r.status = ManaTapResult::Refused;
    r.reason = reason;
    r.unsupported = unsupported;
    return r;
}

void addToCounter(Server_Player *player, int counterId, int delta, GameEventStorage &ges)
{
    Server_Counter *counter = player->getCounters().value(counterId, nullptr);
    if (counter && counter->incrementCount(delta)) {
        Event_SetCounter event;
        event.set_counter_id(counterId);
        event.set_value(counter->getCount());
        ges.enqueueGameEvent(event, player->getPlayerId());
    }
}
} // namespace

ManaTapper::ManaTapper(Server_Game *_game, Server_Player *_player, const rules::CardScriptLibrary &_library)
    : game(_game), player(_player), library(_library)
{
}

int ManaTapper::counterIdFor(Server_Player *player, QChar letter)
{
    const QString name = counterNameFor(letter);
    if (name.isEmpty()) {
        return -1;
    }
    for (const Server_Counter *counter : player->getCounters()) {
        if (counter->getName() == name) {
            return counter->getId();
        }
    }
    return -1;
}

ManaTapResult
ManaTapper::tap(Server_Card *card, int abilityIndex, const QStringList &choice, GameEventStorage &ges) const
{
    if (card->getFaceDown()) {
        return refused(QStringLiteral("face-down permanents are tapped for mana by hand"), true);
    }
    if (card->getTapped()) {
        return refused(QStringLiteral("it is already tapped"));
    }
    const serverrules::FaceChoice chosen = serverrules::chooseFace(library, card);
    if (!chosen.script) {
        return refused(QStringLiteral("no card script for this card"), true);
    }
    if (!chosen) {
        return refused(QStringLiteral("split card: tap it for mana by hand"), true);
    }
    const QList<rules::ManaAbility> abilities = rules::manaAbilities(chosen.script->faces[chosen.face]);
    if (abilities.isEmpty()) {
        return refused(QStringLiteral("this card has no mana ability the server knows"), true);
    }
    if (abilityIndex < 0 || abilityIndex >= abilities.size()) {
        return refused(QStringLiteral("no such mana ability"));
    }
    const rules::ManaAbility &ability = abilities[abilityIndex];
    if (!ability.isSupported()) {
        return refused(QStringLiteral("not automated yet (%1)").arg(ability.unsupported.join(QStringLiteral(", "))),
                       true);
    }
    const QString changer = manaChangingPermanent(game, library);
    if (!changer.isEmpty()) {
        return refused(QStringLiteral("%1 may change what this taps for; tap it by hand").arg(changer), true);
    }

    QString options = ability.options;
    if (ability.commanderIdentity) {
        for (const Server_Card *commander : player->getCommanders()) {
            if (const auto found = library.find(commander->getName())) {
                for (const QChar c : rules::colorIdentity(*found.script)) {
                    if (!options.contains(c)) {
                        options.append(c);
                    }
                }
            }
        }
        if (options.isEmpty()) {
            return refused(QStringLiteral("no commander colour identity to produce mana of"), true);
        }
        QString ordered;
        for (const QChar c : QStringLiteral("WUBRG")) {
            if (options.contains(c)) {
                ordered.append(c);
            }
        }
        options = ordered;
    }

    QString produced = ability.fixed;
    if (ability.choose) {
        QStringList picks;
        if (options.size() == 1) {
            picks = QStringList(ability.amount, options);
        } else if (choice.isEmpty()) {
            ManaTapResult r;
            r.status = ManaTapResult::NeedsChoice;
            for (const QChar c : options) {
                r.options << QString(c);
            }
            r.amount = ability.amount;
            r.abilityIndex = abilityIndex;
            r.restricted = ability.restricted;
            return r;
        } else if (choice.size() == ability.amount) {
            picks = choice;
        } else if (choice.size() == 1) {
            picks = QStringList(ability.amount, choice.first());
        } else {
            return refused(QStringLiteral("choose %1 mana, got %2").arg(ability.amount).arg(choice.size()));
        }
        for (const QString &pick : picks) {
            if (pick.size() != 1 || !options.contains(pick)) {
                return refused(QStringLiteral("%1 is not one of %2").arg(pick, options));
            }
        }
        produced = picks.join(QString());
    }

    ManaRecord record;
    record.cardId = card->getId();
    record.cardName = card->getName();
    for (const QChar letter : produced) {
        const int id = counterIdFor(player, letter);
        if (id < 0) {
            return refused(QStringLiteral("this player has no %1 mana counter").arg(letter));
        }
        record.counterDeltas[id] += 1;
    }

    // Everything checked: tap and add the mana in one batch.
    player->setCardAttrHelper(ges, player->getPlayerId(), ZoneNames::TABLE, card->getId(), AttrTapped,
                              QStringLiteral("1"));
    for (auto it = record.counterDeltas.cbegin(); it != record.counterDeltas.cend(); ++it) {
        addToCounter(player, it.key(), it.value(), ges);
    }
    ManaTapResult r;
    r.status = ManaTapResult::Done;
    r.abilityIndex = abilityIndex;
    r.amount = produced.size();
    r.restricted = ability.restricted;
    r.produced = produced;
    r.record = record;
    return r;
}

QString ManaTapper::undo(Server_Game * /*game*/, Server_Player *player, const ManaRecord &record, GameEventStorage &ges)
{
    Server_CardZone *table = player->getZones().value(ZoneNames::TABLE, nullptr);
    Server_Card *card = table ? table->getCard(record.cardId) : nullptr;
    if (!card || card->getName() != record.cardName) {
        return QStringLiteral("%1 is no longer on the battlefield").arg(record.cardName);
    }
    if (!card->getTapped()) {
        return QStringLiteral("%1 was untapped since").arg(record.cardName);
    }
    for (auto it = record.counterDeltas.cbegin(); it != record.counterDeltas.cend(); ++it) {
        const Server_Counter *counter = player->getCounters().value(it.key(), nullptr);
        if (!counter || counter->getCount() < it.value()) {
            return QStringLiteral("the mana is no longer in the pool");
        }
    }
    player->setCardAttrHelper(ges, player->getPlayerId(), ZoneNames::TABLE, card->getId(), AttrTapped,
                              QStringLiteral("0"));
    for (auto it = record.counterDeltas.cbegin(); it != record.counterDeltas.cend(); ++it) {
        addToCounter(player, it.key(), -it.value(), ges);
    }
    return {};
}
