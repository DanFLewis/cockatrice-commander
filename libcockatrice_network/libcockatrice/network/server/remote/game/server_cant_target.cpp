#include "server_cant_target.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_game.h"
#include "server_player.h"
#include "server_rules_support.h"

#include <functional>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/cant_target.h>
#include <libcockatrice/utility/zone_names.h>

namespace serverrules
{

namespace
{

struct Provider
{
    Server_Player *controller;
    const Server_Card *card;
    const rules::CardFace *face;
    rules::CantTargetStatic spec;
};

QString zoneWord(const QString &zone)
{
    if (zone == ZoneNames::TABLE) {
        return QStringLiteral("battlefield");
    }
    if (zone == ZoneNames::HAND) {
        return QStringLiteral("hand");
    }
    if (zone == ZoneNames::GRAVE) {
        return QStringLiteral("graveyard");
    }
    if (zone == ZoneNames::EXILE) {
        return QStringLiteral("exile");
    }
    return zone;
}

/// The refusal from the first supported static on a face-up permanent for which @p test returns true.
QString firstRefusal(Server_Game *game,
                     const rules::CardScriptLibrary &library,
                     const Server_Player *caster,
                     const Server_Card *targeting,
                     const std::function<bool(const Provider &)> &test)
{
    if (!game || !game->getAutomateCardEffects() || !targeting || !caster) {
        return {};
    }
    // The source of the spell or ability: the spell itself, or the permanent an ability token stands for.
    const Server_Card *source = targeting->isOfferedTrigger() ? targeting->getOfferedTriggerSource() : targeting;
    if (!source) {
        return {};
    }
    const bool isAbility = targeting->isOfferedTrigger();
    const bool isActivated = targeting->isOfferedAbility();
    const QList<Server_Player *> players = livePlayers(game);
    for (Server_Player *controller : players) {
        for (const Server_Card *card : permanentsOf(controller)) {
            const rules::CardFace *face = (card->getFaceDown() || !exists(card)) ? nullptr : faceOf(library, card);
            if (!face) {
                continue;
            }
            for (const rules::ScriptAbility &line : face->statics) {
                const rules::CantTargetStatic spec = rules::CantTargetStatic::parse(line);
                if (!spec.isSupported()) {
                    continue;
                }
                if (isAbility ? (isActivated ? !spec.activated : !spec.triggered) : !spec.spell) {
                    continue;
                }
                const bool casterControls = caster->getPlayerId() == controller->getPlayerId();
                if (!spec.activatorMatches(casterControls)) {
                    continue;
                }
                if (spec.hasSource) {
                    const rules::CardFacts facts = factsOf(library, source, casterControls, source == card, false, card);
                    if (spec.source.matches(facts) != rules::Match::Yes) {
                        continue;
                    }
                }
                const Provider provider{controller, card, face, spec};
                if (!test(provider)) {
                    continue;
                }
                if (spec.condition.conditional) {
                    rules::BoardView board = buildBoard(players, library, controller, card, anyTypeChangingStatic(players, library));
                    board.yourTurn = game->getActivePlayer() == controller->getPlayerId();
                    if (spec.condition.evaluate(spec.condition.measure(board, face->svars)) != rules::Match::Yes) {
                        continue;
                    }
                }
                return card->getName();
            }
        }
    }
    return {};
}

} // namespace

QString cantTargetCardRefusal(Server_Game *game,
                              const rules::CardScriptLibrary &library,
                              const Server_Player *caster,
                              const Server_Card *targeting,
                              const Server_Card *card)
{
    if (!card || !card->getZone()) {
        return {};
    }
    const QString zone = zoneWord(card->getZone()->getName());
    const int cardControllerId = card->getZone()->getPlayer()->getPlayerId();
    const QString by = firstRefusal(game, library, caster, targeting, [&](const Provider &p) {
        if (!p.spec.hasCard || !p.spec.zones.contains(zone)) {
            return false;
        }
        if (p.spec.anyCard) {
            return true;
        }
        const rules::CardFacts facts = factsOf(library, card, cardControllerId == p.controller->getPlayerId(), card == p.card,
                                               p.card->getParentCard() == card, p.card);
        return p.spec.card.matches(facts) == rules::Match::Yes;
    });
    return by.isEmpty() ? QString() : QStringLiteral("%1 can't be targeted: %2 forbids it").arg(card->getName(), by);
}

QString cantTargetPlayerRefusal(Server_Game *game,
                                const rules::CardScriptLibrary &library,
                                const Server_Player *caster,
                                const Server_Card *targeting,
                                const Server_Player *player)
{
    const QString by = firstRefusal(game, library, caster, targeting, [&](const Provider &p) {
        return p.spec.playerMatches(player->getPlayerId() == p.controller->getPlayerId());
    });
    return by.isEmpty() ? QString() : QStringLiteral("that player can't be targeted: %1 forbids it").arg(by);
}

} // namespace serverrules
