// PeekAndReveal: the resolve side. The support side is libcockatrice/rules/effects/peek_reveal.cpp.
// The caster looks at the top N cards of their library through the prompt protocol (the card names go only to the
// responder, as for Scry and Dig) and/or reveals them to everyone in a notice; either way the cards stay where they
// are. The cards can be remembered for the links after it. Planning reads the library and changes nothing.

#include "../effect_handler.h"
#include "choice_handlers.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"

#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::findLivePlayer;
using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("PeekAndReveal");
constexpr int kMaxPeek = 20;

bool isTrue(const rules::ScriptAbility &link, const QString &key)
{
    return link.param(key).trimmed() == QLatin1String("True");
}

class PeekRevealEffect : public PlannedEffect
{
public:
    PeekRevealEffect(Server_Player *_player, int _count, QStringList _names, bool _reveal, QString _spellName)
        : player(_player), count(_count), names(std::move(_names)), reveal(_reveal), spellName(std::move(_spellName))
    {
    }

    void execute(GameEventStorage &ges, QList<ResolveUndoStep> &) override
    {
        // Nothing moves, so there is nothing to undo; the notice is the whole effect.
        Event_GameLogNotice notice;
        notice.set_notice_type(Event_GameLogNotice::LIBRARY_LOOKED);
        notice.set_card_name(spellName.toStdString());
        notice.set_zone_name(ZoneNames::DECK);
        notice.set_value(count);
        notice.set_reason((reveal ? QStringLiteral("revealed %1").arg(names.join(QStringLiteral(", ")))
                                  : QStringLiteral("looked at the top %1 card(s)").arg(count))
                              .toStdString());
        ges.enqueueGameEvent(notice, player->getPlayerId());
    }

private:
    Server_Player *player;
    int count;
    QStringList names;
    bool reveal;
    QString spellName;
};

class PeekRevealHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("PeekAndReveal")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        bool ok = true;
        const int amount = link.has(QStringLiteral("PeekAmount")) ? link.param(QStringLiteral("PeekAmount")).trimmed().toInt(&ok) : 1;
        if (!ok || amount < 1 || amount > kMaxPeek) {
            return QStringLiteral("PeekAndReveal needs a number of cards from 1 to %1; resolve it by hand").arg(kMaxPeek);
        }
        if (link.has(QStringLiteral("ValidTgts")) ||
            (link.has(QStringLiteral("Defined")) && link.param(QStringLiteral("Defined")).trimmed() != QLatin1String("You"))) {
            return QStringLiteral("PeekAndReveal of another player's library; resolve it by hand");
        }
        const bool peek = !isTrue(link, QStringLiteral("NoPeek"));
        const bool reveal = !isTrue(link, QStringLiteral("NoReveal"));
        Server_Player *p = ctx.caster;
        Server_CardZone *deck = p ? p->getZones().value(ZoneNames::DECK) : nullptr;
        if (!deck) {
            return QStringLiteral("the caster's library is unavailable");
        }
        const int n = qMin(amount, int(deck->getCards().size()));
        QList<Server_Card *> looked = deck->getCards().mid(0, n);
        const bool remember = (peek && isTrue(link, QStringLiteral("RememberPeeked"))) ||
                              (reveal && isTrue(link, QStringLiteral("RememberRevealed")));
        if (remember && !ctx.remembered) {
            return QStringLiteral("this effect remembers cards and has nowhere to keep them; resolve it by hand");
        }
        QStringList names;
        for (const Server_Card *c : looked) {
            names.append(c->getName());
        }
        if (peek && n > 0) {
            PromptSpec spec;
            spec.kind = PromptSpec::PickCards;
            spec.responderId = p->getPlayerId();
            spec.min = 0;
            spec.max = 0;
            spec.text = QStringLiteral("Look at the top %1 card(s) of your library. Nothing is moved.").arg(n);
            for (int i = 0; i < looked.size(); ++i) {
                PromptOption o;
                o.key = QStringLiteral("c%1").arg(looked[i]->getId());
                o.label = looked[i]->getName();
                o.playerId = p->getPlayerId();
                o.zoneName = ZoneNames::DECK;
                o.cardId = i; // the prompt looks cards up in the hidden library by position
                spec.options.append(o);
            }
            QStringList keys;
            if (!ctx.ask(spec, keys)) {
                return {};
            }
        }
        if (remember) {
            for (Server_Card *c : looked) {
                ctx.remembered->cards.append(c);
            }
            ctx.remembered->produced = true;
        }
        out.effects.append(std::make_shared<PeekRevealEffect>(p, n, names, reveal, nameOf(ctx.spell)));
        return {};
    }

    QString checkUndo(Server_Game *, const ResolveUndoStep &) const override
    {
        return {};
    }

    void undo(Server_Game *, const ResolveUndoStep &, GameEventStorage &) const override
    {
    }
};

} // namespace

namespace effecthandlers
{

std::shared_ptr<const EffectHandler> makePeekRevealHandler()
{
    return std::make_shared<PeekRevealHandler>();
}

} // namespace effecthandlers
