#include "server_pt_statics.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"
#include "server_rules_support.h"

#include <QList>
#include <QPair>
#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/pt_static.h>
#include <libcockatrice/utility/zone_names.h>

namespace
{

/// A face-up permanent with at least one static that touches P/T.
struct Source
{
    const Server_Card *card;
    const Server_Player *controller;
    QList<rules::PtStatic> statics;
};

struct Update
{
    Server_Player *controller;
    Server_Card *card;
    QString value;
};

} // namespace

void recomputePtStatics(Server_Game *game, const rules::CardScriptLibrary &library, GameEventStorage &ges)
{
    const QList<Server_Player *> players = serverrules::livePlayers(game);

    QList<Source> sources;
    for (Server_Player *player : players) {
        const Server_CardZone *table = player->getZones().value(ZoneNames::TABLE);
        if (!table) {
            continue;
        }
        for (const Server_Card *card : table->getCards()) {
            const rules::CardFace *face = card->getFaceDown() ? nullptr : serverrules::faceOf(library, card);
            if (!face) {
                continue;
            }
            Source source{card, player, {}};
            for (const rules::ScriptAbility &ability : face->statics) {
                const rules::PtStatic ptStatic = rules::PtStatic::parse(ability);
                if (ptStatic.kind != rules::PtStatic::None) {
                    source.statics.append(ptStatic);
                }
            }
            if (!source.statics.isEmpty()) {
                sources.append(source);
            }
        }
    }

    // Work everything out before sending anything, so the events can't change what is being read.
    QList<Update> updates;
    for (Server_Player *player : players) {
        const Server_CardZone *table = player->getZones().value(ZoneNames::TABLE);
        if (!table) {
            continue;
        }
        for (Server_Card *card : table->getCards()) {
            int power = 0;
            int toughness = 0;
            if (card->getFaceDown() || card->getPtOverride() ||
                !serverrules::basePtOf(library, card, power, toughness)) {
                continue;
            }
            const QString base = QStringLiteral("%1/%2").arg(power).arg(toughness);
            bool manual = false;
            for (const Source &source : sources) {
                const rules::CardFacts facts = serverrules::factsOf(
                    library, card, source.controller == player, source.card == card, source.card->getParentCard() == card);
                for (const rules::PtStatic &ptStatic : source.statics) {
                    const rules::Match match = ptStatic.affected.matches(facts);
                    if (match == rules::Match::No) {
                        continue;
                    }
                    if (ptStatic.kind == rules::PtStatic::Additive && match == rules::Match::Yes) {
                        power += ptStatic.power;
                        toughness += ptStatic.toughness;
                    } else {
                        manual = true; // a static the server can't evaluate, or can't tell applies
                    }
                }
            }
            if (manual) {
                // Never computed: show the base rather than a blank. Otherwise keep the last number.
                if (card->getPT().isEmpty()) {
                    updates.append({player, card, base});
                }
                continue;
            }
            const QString value = QStringLiteral("%1/%2").arg(power).arg(toughness);
            if (value != card->getPT()) {
                updates.append({player, card, value});
            }
        }
    }

    for (const Update &update : updates) {
        update.controller->setCardAttrHelper(ges, update.controller->getPlayerId(), ZoneNames::TABLE,
                                             update.card->getId(), AttrPT, update.value);
    }
}
