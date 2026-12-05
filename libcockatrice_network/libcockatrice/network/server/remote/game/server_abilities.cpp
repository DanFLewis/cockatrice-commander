#include "server_abilities.h"

#include "server_card.h"
#include "server_cardzone.h"
#include "server_player.h"
#include "server_rules_support.h"

#include <libcockatrice/rules/card_script_library.h>
#include <libcockatrice/rules/script_support.h>
#include <libcockatrice/utility/string_limits.h>
#include <libcockatrice/utility/zone_names.h>

namespace
{
QString annotationFor(const rules::ScriptAbility &ability, const QString &name)
{
    QString text = ability.param(QStringLiteral("SpellDescription")).trimmed();
    text.replace(QLatin1String("CARDNAME"), name);
    text.replace(QLatin1String("NICKNAME"), name);
    if (text.isEmpty()) {
        text = QStringLiteral("Activated ability of %1.").arg(name);
    }
    text = QStringLiteral("Ability: %1 Resolve to run it, or move it away to decline.").arg(text);
    return text.left(MAX_TEXT_LENGTH);
}

AbilityActivation refused(AbilityActivation result, const QString &reason, bool unsupported)
{
    result.reason = reason;
    result.unsupported = unsupported;
    return result;
}
} // namespace

AbilityActivation activateAbility(Server_Player *player,
                                  const rules::CardScriptLibrary &library,
                                  Server_Card *source,
                                  int abilityIndex,
                                  GameEventStorage &ges)
{
    AbilityActivation result;
    if (source->getFaceDown()) {
        return refused(result, QStringLiteral("face-down permanents are activated by hand"), true);
    }
    result.cardName = source->getName();
    const serverrules::FaceChoice choice = serverrules::chooseFace(library, source);
    if (!choice.script) {
        return refused(result, QStringLiteral("no card script for this card"), true);
    }
    if (!choice) {
        return refused(result, QStringLiteral("split card: activate the half you mean by hand"), true);
    }
    const rules::CardFace &face = choice.script->faces[choice.face];
    if (abilityIndex < 0 || abilityIndex >= face.abilities.size() ||
        face.abilities[abilityIndex].kind != QLatin1String("AB")) {
        return refused(result, QStringLiteral("this card has no activated ability %1").arg(abilityIndex), false);
    }
    const rules::ScriptAbility &ability = face.abilities[abilityIndex];
    if (ability.api == QLatin1String("Mana")) {
        return refused(result, QStringLiteral("a mana ability: tap it for mana instead"), true);
    }
    const rules::FaceSupport support = rules::checkSupport(face);
    if (support.vetoed) {
        return refused(result,
                       QStringLiteral("this card has effects the server does not automate (%1)")
                           .arg(support.vetoReasons.join(QStringLiteral(", "))),
                       true);
    }
    const QString tag = QStringLiteral("A:%1").arg(abilityIndex);
    for (const rules::AbilitySupport &a : support.abilities) {
        if (a.source == tag && !a.supported) {
            return refused(result, QStringLiteral("not automated yet (%1)").arg(a.reasons.join(QStringLiteral(", "))),
                           true);
        }
    }
    Server_CardZone *stack = player->getZones().value(ZoneNames::STACK, nullptr);
    if (!stack) {
        return refused(result, QStringLiteral("there is no stack to put the ability on"), true);
    }
    Server_Card *token = player->createTokenCard(stack, {source->getName(), source->getProviderId()},
                                                 stack->getCards().size(), 0,
                                                 annotationFor(ability, source->getName()), true, ges);
    token->setActiveFace(source->getActiveFace());
    token->setOfferedAbility(abilityIndex, source);
    result.token = token;
    return result;
}
