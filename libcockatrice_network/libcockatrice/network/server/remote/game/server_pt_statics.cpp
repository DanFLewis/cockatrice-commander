#include "server_pt_statics.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"
#include "server_rules_support.h"

#include <QList>
#include <QPair>
#include <optional>
#include <libcockatrice/protocol/pb/card_attributes.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/count_expr.h>
#include <libcockatrice/rules/pt_static.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/utility/zone_names.h>

namespace
{

/// A static with its amounts worked out. An amount that can't be known right now leaves known false.
struct Resolved
{
    rules::PtStatic ptStatic;
    bool known = true;
    int power = 0;
    int toughness = 0;
};

/// A face-up permanent with at least one static that touches other cards' P/T.
struct Source
{
    const Server_Card *card;
    const Server_Player *controller;
    QList<Resolved> statics;
};

struct Update
{
    Server_Player *controller;
    Server_Card *card;
    QString value;
};

/// What counts can see from @p source's side of the table. Face-down permanents carry no types.
rules::BoardView buildBoard(const QList<Server_Player *> &players,
                            const rules::CardScriptLibrary &library,
                            const Server_Player *controller,
                            const Server_Card *source,
                            bool typesMutable)
{
    rules::BoardView board;
    for (const Server_Player *player : players) {
        const bool mine = player == controller;
        if (const Server_CardZone *table = player->getZones().value(ZoneNames::TABLE)) {
            for (const Server_Card *card : table->getCards()) {
                rules::CardFacts facts = serverrules::factsOf(library, card, mine, card == source);
                if (card->getFaceDown()) {
                    facts.typesKnown = false;
                    facts.types.clear();
                }
                facts.typesMutable = typesMutable;
                board.battlefield.append(facts);
            }
        }
        if (const Server_CardZone *grave = player->getZones().value(ZoneNames::GRAVE)) {
            for (const Server_Card *card : grave->getCards()) {
                rules::CardFacts facts = serverrules::factsOf(library, card, mine);
                facts.ownerKnown = true; // a graveyard belongs to its owner
                facts.youOwn = mine;
                (mine ? board.yourGraveyard : board.oppGraveyards).append(facts);
            }
        }
        const Server_CardZone *hand = player->getZones().value(ZoneNames::HAND);
        const int handSize = hand ? hand->getCards().size() : 0;
        if (mine) {
            board.yourHandSize = handSize;
        } else {
            board.oppHandSizes.append(handSize);
        }
    }
    return board;
}

/// True when any face-up permanent has a static that adds, removes or sets types. Then no type test
/// on a battlefield card can be trusted, and what relies on one is left manual.
bool anyTypeChangingStatic(const QList<Server_Player *> &players, const rules::CardScriptLibrary &library)
{
    for (const Server_Player *player : players) {
        const Server_CardZone *table = player->getZones().value(ZoneNames::TABLE);
        if (!table) {
            continue;
        }
        for (const Server_Card *card : table->getCards()) {
            const rules::CardFace *face = card->getFaceDown() ? nullptr : serverrules::faceOf(library, card);
            if (!face) {
                continue;
            }
            for (const rules::ScriptAbility &ability : face->statics) {
                if (rules::changesTypes(ability)) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool usesCount(const rules::PtStatic &ptStatic)
{
    return ptStatic.power.expr || ptStatic.toughness.expr;
}

/// The printed P/T of a card whose characteristic-defining static the server can't evaluate (`*/*`).
/// Empty when it is already showing that or nothing was ever computed, so nothing needs sending.
QString printedPtToRestore(const Server_Card *card, const rules::CardFace &face)
{
    return (card->getPT().isEmpty() || card->getPT() == face.pt) ? QString() : face.pt;
}

} // namespace

void recomputePtStatics(Server_Game *game,
                        const rules::CardScriptLibrary &library,
                        GameEventStorage &ges,
                        QSet<const Server_Card *> *uncertain)
{
    if (uncertain) {
        uncertain->clear();
    }
    const QList<Server_Player *> players = serverrules::livePlayers(game);
    const bool typesMutable = anyTypeChangingStatic(players, library);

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
            std::optional<rules::BoardView> board;
            for (const rules::ScriptAbility &ability : face->statics) {
                Resolved resolved{rules::PtStatic::parse(ability, face->svars)};
                if (resolved.ptStatic.kind == rules::PtStatic::None ||
                    resolved.ptStatic.kind == rules::PtStatic::Cda) { // those define their own card, below
                    continue;
                }
                if (resolved.ptStatic.kind == rules::PtStatic::Additive && usesCount(resolved.ptStatic)) {
                    if (!board) {
                        board = buildBoard(players, library, player, card, typesMutable);
                    }
                    const auto power = resolved.ptStatic.power.evaluate(*board);
                    const auto toughness = resolved.ptStatic.toughness.evaluate(*board);
                    resolved.known = power && toughness;
                    resolved.power = power.value_or(0);
                    resolved.toughness = toughness.value_or(0);
                } else {
                    resolved.power = resolved.ptStatic.power.constant;
                    resolved.toughness = resolved.ptStatic.toughness.constant;
                }
                source.statics.append(resolved);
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
            if (card->getFaceDown() || card->getPtOverride()) {
                continue;
            }
            int power = 0;
            int toughness = 0;
            const rules::CardFace *face = serverrules::faceOf(library, card);
            bool hasCda = false;
            if (face) {
                // Layer 7a: a characteristic-defining static sets the card's own base P/T.
                QList<rules::PtStatic> cdas;
                bool manualCda = false;
                for (const rules::ScriptAbility &ability : face->statics) {
                    const rules::PtStatic ptStatic = rules::PtStatic::parse(ability, face->svars);
                    if (ptStatic.kind == rules::PtStatic::Cda) {
                        cdas.append(ptStatic);
                    } else if (ptStatic.kind != rules::PtStatic::None && ptStatic.defining) {
                        manualCda = true;
                    }
                }
                hasCda = !cdas.isEmpty() || manualCda;
                if (hasCda) {
                    std::optional<int> setPower;
                    std::optional<int> setToughness;
                    bool setsPower = false;
                    bool setsToughness = false;
                    bool unknown = false;
                    std::optional<rules::BoardView> board;
                    for (const rules::PtStatic &cda : cdas) {
                        if (!board && usesCount(cda)) {
                            board = buildBoard(players, library, player, card, typesMutable);
                        }
                        const rules::BoardView empty;
                        const rules::BoardView &view = board ? *board : empty;
                        if (cda.setsPower) {
                            manualCda = manualCda || setsPower; // the same side set twice
                            setsPower = true;
                            setPower = cda.power.evaluate(view);
                            unknown = unknown || !setPower;
                        }
                        if (cda.setsToughness) {
                            manualCda = manualCda || setsToughness;
                            setsToughness = true;
                            setToughness = cda.toughness.evaluate(view);
                            unknown = unknown || !setToughness;
                        }
                    }
                    // The side no static sets is the printed one, which has to be a plain number.
                    QString powerSide;
                    QString toughnessSide;
                    const bool split = rules::splitPT(face->pt, powerSide, toughnessSide);
                    if (!setsPower) {
                        manualCda = manualCda || !split || !rules::parsePTSide(powerSide, power);
                    }
                    if (!setsToughness) {
                        manualCda = manualCda || !split || !rules::parsePTSide(toughnessSide, toughness);
                    }
                    if (manualCda || unknown) {
                        if (uncertain) {
                            uncertain->insert(card);
                        }
                        // Don't leave a stale number on a card the server can no longer work out.
                        const QString printed = printedPtToRestore(card, *face);
                        if (!printed.isEmpty()) {
                            updates.append({player, card, printed});
                        }
                        continue;
                    }
                    power = setsPower ? *setPower : power;
                    toughness = setsToughness ? *setToughness : toughness;
                }
            }
            if (!hasCda && !serverrules::basePtOf(library, card, power, toughness)) {
                if (uncertain) {
                    uncertain->insert(card);
                }
                continue;
            }
            const QString base = QStringLiteral("%1/%2").arg(power).arg(toughness);
            bool manual = false;
            for (const Source &source : sources) {
                rules::CardFacts facts = serverrules::factsOf(
                    library, card, source.controller == player, source.card == card, source.card->getParentCard() == card);
                facts.typesMutable = typesMutable;
                for (const Resolved &resolved : source.statics) {
                    const rules::Match match = resolved.ptStatic.affected.matches(facts);
                    if (match == rules::Match::No) {
                        continue;
                    }
                    if (resolved.ptStatic.kind == rules::PtStatic::Additive && resolved.known &&
                        match == rules::Match::Yes) {
                        power += resolved.power;
                        toughness += resolved.toughness;
                    } else {
                        manual = true; // a static the server can't evaluate, or can't tell applies
                    }
                }
            }
            if (manual) {
                if (uncertain) {
                    uncertain->insert(card);
                }
                if (hasCda) {
                    // Don't leave a stale number on a card the server can no longer work out.
                    const QString printed = printedPtToRestore(card, *face);
                    if (!printed.isEmpty()) {
                        updates.append({player, card, printed});
                    }
                    continue;
                }
                // Never computed: show the base rather than a blank. Otherwise keep the last number.
                if (card->getPT().isEmpty()) {
                    updates.append({player, card, base});
                }
                continue;
            }
            // Layer 7c: +1/+1 and -1/-1 counters.
            // Only counters registered by name count; an old client's plain ids 100/101 never did.
            int counterDelta = 0;
            for (auto it = card->getCounters().cbegin(); it != card->getCounters().cend(); ++it) {
                const QString type = card->getCounterType(it.key());
                if (type == QLatin1String("+1/+1")) {
                    counterDelta += it.value();
                } else if (type == QLatin1String("-1/-1")) {
                    counterDelta -= it.value();
                }
            }
            power += counterDelta;
            toughness += counterDelta;
            // Layer 7c: until-end-of-turn buffs from Pump and PumpAll come after every static.
            int eotPower = 0;
            int eotToughness = 0;
            game->eotDeltaOf(player->getPlayerId(), card->getId(), eotPower, eotToughness);
            power += eotPower;
            toughness += eotToughness;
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
