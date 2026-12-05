// Mode$ SpellCast: a card put on a stack from a hand or command zone (parsed by trigger_spellcast.h).

#include "../trigger_mode.h"
#include "../trigger_spellcast.h"

namespace rules
{

namespace
{

/// The spell passes the trigger's ValidCard$ (a clear yes only), its ValidActivatingPlayer$ and its turn filter.
bool spellMatches(const TriggerSpec &spec, const TriggerContext &context)
{
    using Filter = TriggerSpec::PlayerFilter;
    if ((spec.activator == Filter::You && !context.casterIsController) ||
        (spec.activator == Filter::Opponent && context.casterIsController)) {
        return false;
    }
    // PlayerTurn$ / OpponentTurn$ are about the watcher's controller, as for Phase triggers.
    if ((spec.turn == TriggerSpec::TurnFilter::YourTurn && !context.controllerIsTurnPlayer) ||
        (spec.turn == TriggerSpec::TurnFilter::OpponentTurn && context.controllerIsTurnPlayer)) {
        return false;
    }
    return spec.spellFilter.matches(context.spell) == Match::Yes;
}

} // namespace

void registerSpellCastTrigger(TriggerModeRegistry &registry)
{
    TriggerMode mode;
    mode.name = QStringLiteral("SpellCast");
    mode.apis = {QStringLiteral("SpellCast"), QStringLiteral("SpellCastOrCopy")};
    mode.parse = parseSpellCast;
    mode.checksChain = true;

    TriggerEventRule cast;
    cast.event = TriggerSpec::Event::SpellCast;
    cast.matches = spellMatches;
    cast.subjectIsSpell = true;
    cast.defaultText = QStringLiteral("When a spell is cast.");
    mode.events.append(cast);

    registry.add(mode);
}

} // namespace rules
