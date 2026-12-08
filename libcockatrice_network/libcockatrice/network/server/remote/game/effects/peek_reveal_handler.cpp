// PeekAndReveal: the resolve side. The support side is libcockatrice/rules/effects/peek_reveal.cpp.
// The caster looks at the top N cards of their library through the prompt protocol (the card names go only to the
// responder, as for Scry and Dig) and/or reveals them to everyone in a notice; either way the cards stay where they
// are. With RevealValid$ only the matching cards are revealed, and RevealOptional$ asks the caster first. The cards
// can be remembered for the links after it. Planning reads the library and changes nothing.

#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"
#include "../server_rules_support.h"
#include "choice_handlers.h"

#include <libcockatrice/protocol/pb/event_game_log_notice.pb.h>
#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/valid_selector.h>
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
        QString what = QStringLiteral("looked at the top %1 card(s)").arg(count);
        if (reveal) {
            what = names.isEmpty() ? QStringLiteral("revealed nothing")
                                   : QStringLiteral("revealed %1").arg(names.join(QStringLiteral(", ")));
        }
        notice.set_reason(what.toStdString());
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
        const int amount =
            link.has(QStringLiteral("PeekAmount")) ? link.param(QStringLiteral("PeekAmount")).trimmed().toInt(&ok) : 1;
        if (!ok || amount < 1 || amount > kMaxPeek) {
            return QStringLiteral("PeekAndReveal needs a number of cards from 1 to %1; resolve it by hand")
                .arg(kMaxPeek);
        }
        if (link.has(QStringLiteral("ValidTgts")) ||
            (link.has(QStringLiteral("Defined")) &&
             link.param(QStringLiteral("Defined")).trimmed() != QLatin1String("You"))) {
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
        const bool rememberPeeked = peek && isTrue(link, QStringLiteral("RememberPeeked"));
        const bool rememberRevealed = reveal && isTrue(link, QStringLiteral("RememberRevealed"));
        if ((rememberPeeked || rememberRevealed) && !ctx.remembered) {
            return QStringLiteral("this effect remembers cards and has nowhere to keep them; resolve it by hand");
        }
        QList<Server_Card *> revealed = reveal ? looked : QList<Server_Card *>();
        const QString valid = link.param(QStringLiteral("RevealValid")).trimmed();
        if (reveal && !valid.isEmpty()) {
            const rules::ValidSelector selector = rules::ValidSelector::parse(valid);
            if (!ctx.library || !selector.unsupported.isEmpty()) {
                return QStringLiteral("the server can't check which cards are %1; resolve it by hand").arg(valid);
            }
            revealed.clear();
            for (Server_Card *c : looked) {
                rules::CardFacts facts = serverrules::factsOf(*ctx.library, c, true, false, false, ctx.sourcePermanent);
                facts.ownerKnown = true; // a library is its owner's
                facts.youOwn = true;
                const rules::Match m = selector.matches(facts);
                if (m == rules::Match::Unknown) {
                    // The message is public: it must not name the hidden card.
                    return QStringLiteral("can't tell whether a card there is %1; resolve it by hand").arg(valid);
                }
                if (m == rules::Match::Yes) {
                    revealed.append(c);
                }
            }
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
        if (reveal && n > 0 && isTrue(link, QStringLiteral("RevealOptional"))) {
            // Asked even when nothing matches, so the others can't tell from the question what is on top. A caster who
            // saw the cards is only offered a reveal that would show something; one who didn't is not told.
            PromptSpec confirm;
            confirm.kind = PromptSpec::Confirm;
            confirm.responderId = p->getPlayerId();
            confirm.text = QStringLiteral("Reveal from the top of your library?");
            if (!peek || !revealed.isEmpty()) {
                confirm.options.append({QStringLiteral("yes"), QStringLiteral("Reveal")});
            }
            confirm.options.append({QStringLiteral("no"), QStringLiteral("Don't reveal")});
            QStringList answer;
            if (!ctx.ask(confirm, answer)) {
                return {};
            }
            if (answer.value(0) != QLatin1String("yes")) {
                revealed.clear();
            }
        }
        if (rememberPeeked || rememberRevealed) {
            for (Server_Card *c : rememberPeeked ? looked : revealed) {
                ctx.remembered->cards.append(c);
            }
            ctx.remembered->produced = true;
        }
        QStringList names;
        for (const Server_Card *c : revealed) {
            names.append(c->getName());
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
