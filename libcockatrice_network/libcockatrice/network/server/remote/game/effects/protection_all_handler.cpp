// ProtectionAll: the resolve side. The support side is libcockatrice/rules/effects/protection_all.cpp.
//
// Every permanent matching ValidCards$ gets protection from a colour until end of turn, as the same buff the single
// Protection effect uses (EndOfTurnBuff::addKeywords "Protection:Card.<Color>"). The matching permanents are read when
// the link is planned. `Gains$ Choice` asks the controller for one colour (PICK_MODE), `Gains$ ChosenColor` reads the
// colour the ability's permanent chose (none chosen keeps the link manual), fixed colours grant each. The server does
// not enforce protection (combat and targeting already read the keyword). Permanents an earlier link of the same
// resolve makes are not seen (a resolve that plans tokens first stays manual). At most 200 permanents are changed; the
// rest stay manual. Undo removes the buffs.

#include "../effect_handler.h"
#include "../server_card.h"
#include "../server_cardzone.h"
#include "../server_game.h"
#include "../server_player.h"
#include "../server_rules_support.h"

#include <libcockatrice/rules/card_script.h>
#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/gap_report.h>
#include <libcockatrice/rules/valid_selector.h>
#include <libcockatrice/utility/zone_names.h>

using effecthandlers::nameOf;

namespace
{

const QString kFamily = QStringLiteral("ProtectionAll");
constexpr int kMaxCards = 200;

QString capitalized(const QString &color)
{
    return color.isEmpty() ? color : color.at(0).toUpper() + color.mid(1).toLower();
}

class ProtectionAllEffect : public PlannedEffect
{
public:
    struct Entry
    {
        Server_Player *controller;
        int cardId;
    };

    ProtectionAllEffect(Server_Game *_game, QList<Entry> _entries, QStringList _colors, QString _sourceName)
        : game(_game), entries(std::move(_entries)), colors(std::move(_colors)), sourceName(std::move(_sourceName))
    {
    }

    void execute(GameEventStorage &, QList<ResolveUndoStep> &undoSteps) override
    {
        QList<EndOfTurnBuff> buffs;
        for (const Entry &entry : entries) {
            Server_CardZone *table = entry.controller->getZones().value(ZoneNames::TABLE);
            if (!table || !table->getCard(entry.cardId)) {
                continue; // it left since the plan: skip, never refuse
            }
            EndOfTurnBuff buff;
            buff.targetPlayerId = entry.controller->getPlayerId();
            buff.targetCardId = entry.cardId;
            buff.sourceName = sourceName;
            for (const QString &color : colors) {
                buff.addKeywords.append(QStringLiteral("Protection:Card.%1").arg(capitalized(color)));
            }
            buffs.append(buff);
        }
        if (buffs.isEmpty()) {
            return;
        }
        game->addEotBuffs(buffs);
        ResolveUndoStep step;
        step.kind = ResolveUndoStep::Handler;
        step.handler = kFamily;
        step.playerId = buffs.first().targetPlayerId;
        step.addedBuffs = buffs;
        undoSteps.append(step);
    }

private:
    Server_Game *game;
    QList<Entry> entries;
    QStringList colors;
    QString sourceName;
};

class ProtectionAllHandler : public EffectHandler
{
public:
    QString family() const override
    {
        return kFamily;
    }

    QStringList apis() const override
    {
        return {QStringLiteral("ProtectionAll")};
    }

    QString plan(const rules::ScriptAbility &link, const EffectPlanContext &ctx, EffectPlan &out) const override
    {
        if (ctx.targeted || !ctx.library || !ctx.caster) {
            return QStringLiteral("%1 with a target is not resolved by the server yet").arg(link.api);
        }
        if (ctx.tokensPlanned && *ctx.tokensPlanned > 0) {
            return QStringLiteral("tokens made earlier in this resolve may be affected; give protection by hand");
        }
        const QString gains = link.param(QStringLiteral("Gains")).trimmed();
        QStringList colors;
        if (gains == QLatin1String("Choice")) {
            PromptSpec prompt;
            prompt.kind = PromptSpec::PickMode;
            prompt.responderId = ctx.caster->getPlayerId();
            prompt.min = 1;
            prompt.max = 1;
            prompt.text = QStringLiteral("Choose a color for protection");
            for (const QString &color : {QStringLiteral("white"), QStringLiteral("blue"), QStringLiteral("black"),
                                         QStringLiteral("red"), QStringLiteral("green")}) {
                PromptOption o;
                o.key = color;
                o.label = capitalized(color);
                prompt.options.append(o);
            }
            QStringList keys;
            if (!ctx.ask(prompt, keys)) {
                return {};
            }
            colors = keys.mid(0, 1);
        } else if (gains == QLatin1String("ChosenColor")) {
            const QString chosen = ctx.sourcePermanent ? ctx.sourcePermanent->getChosenColor().toLower() : QString();
            if (chosen.isEmpty()) {
                return QStringLiteral("no color has been chosen; give protection by hand");
            }
            colors = {chosen};
        } else {
            for (const QString &part : gains.split(QLatin1Char(','))) {
                colors.append(part.trimmed());
            }
        }
        if (colors.isEmpty() || colors.first().isEmpty()) {
            return QStringLiteral("no color was chosen; give protection by hand");
        }
        const QString valid = link.param(QStringLiteral("ValidCards"));
        const rules::ValidSelector selector = rules::ValidSelector::parse(valid);
        QList<ProtectionAllEffect::Entry> entries;
        int omitted = 0;
        for (Server_Player *p : ctx.players) {
            Server_CardZone *table = p->getZones().value(ZoneNames::TABLE);
            for (Server_Card *permanent : table ? table->getCards() : QList<Server_Card *>()) {
                if (!serverrules::exists(permanent) || permanent->getFaceDown() ||
                    (ctx.isLeaving && ctx.isLeaving(permanent))) {
                    continue;
                }
                const rules::Match m = selector.matches(serverrules::factsOf(
                    *ctx.library, permanent, p == ctx.caster, ctx.sourcePermanent && permanent == ctx.sourcePermanent,
                    ctx.sourcePermanent && ctx.sourcePermanent->getParentCard() == permanent));
                if (m == rules::Match::Unknown) {
                    return QStringLiteral("can't tell whether %1 is %2; resolve it by hand")
                        .arg(nameOf(permanent), valid);
                }
                if (m != rules::Match::Yes) {
                    continue;
                }
                if (entries.size() >= kMaxCards) {
                    ++omitted;
                } else {
                    entries.append({p, permanent->getId()});
                }
            }
        }
        if (omitted > 0) {
            rules::reportGap(QStringLiteral("manual:capped"), QString::number(omitted));
        }
        out.effects.append(std::make_shared<ProtectionAllEffect>(
            ctx.game, entries, colors, ctx.spell && !ctx.spell->getFaceDown() ? ctx.spell->getName() : QString()));
        return {};
    }

    QString checkUndo(Server_Game *game, const ResolveUndoStep &step) const override
    {
        for (const EndOfTurnBuff &added : step.addedBuffs) {
            bool found = false;
            for (const EndOfTurnBuff &buff : game->getEotBuffs()) {
                found = found || buff == added;
            }
            if (!found) {
                return QStringLiteral("the protection has already ended");
            }
        }
        return {};
    }

    void undo(Server_Game *game, const ResolveUndoStep &step, GameEventStorage &) const override
    {
        game->removeEotBuffs(step.addedBuffs);
    }
};

} // namespace

std::shared_ptr<const EffectHandler> effecthandlers::makeProtectionAllHandler()
{
    return std::make_shared<ProtectionAllHandler>();
}
