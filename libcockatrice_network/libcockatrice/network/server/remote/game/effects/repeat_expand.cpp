// ALTER-REPEAT: the resolve side of `Repeat` (the support check is libcockatrice_rules effects/repeat.cpp). The
// resolver's expand step plans the RepeatSubAbility$ chain MaxRepeat$ times in a row, each pass after the last.

#include "../effect_support.h"

#include <libcockatrice/rules/card_script.h>

namespace effectsupport
{

void repeatPasses(const rules::ScriptAbility &link,
                  EffectPlanContext ctx,
                  const QList<Server_Player *> &players,
                  bool *halted,
                  QString *refusal,
                  const std::function<void(const rules::ScriptAbility &pass)> &pass)
{
    ctx.players = players;
    const QString head = link.param(QStringLiteral("RepeatSubAbility")).trimmed();
    const rules::ScriptAbility first =
        ctx.svars ? rules::ScriptAbility::parse(ctx.svars->value(head)) : rules::ScriptAbility();
    int times = 0;
    if (!first.isValid() || !amountOf(link, QStringLiteral("MaxRepeat"), ctx, &times)) {
        *halted = true;
        *refusal = QStringLiteral("can't work out how many times to repeat (MaxRepeat$ %1); resolve it by hand")
                       .arg(link.param(QStringLiteral("MaxRepeat")).trimmed());
        return;
    }
    int passLinks = 0;
    for (QString key = head; !key.isEmpty() && passLinks <= 8; ++passLinks) {
        key = rules::ScriptAbility::parse(ctx.svars->value(key)).param(QStringLiteral("SubAbility")).trimmed();
    }
    if (times * passLinks > 64) {
        *halted = true;
        *refusal = QStringLiteral("this repeats too many effects to plan; resolve it by hand");
        return;
    }
    for (int i = 0; i < times && !*halted; ++i) {
        pass(first);
    }
}

} // namespace effectsupport
