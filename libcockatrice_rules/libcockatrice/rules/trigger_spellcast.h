#ifndef COCKATRICE_RULES_TRIGGER_SPELLCAST_H
#define COCKATRICE_RULES_TRIGGER_SPELLCAST_H

#include "card_script.h"
#include "valid_selector.h"

#include <QList>
#include <QString>
#include <QStringList>

namespace rules
{

struct TriggerSpec;

/// What a spell cast looks like to a `Mode$ SpellCast` trigger: the spell as a card, plus its colours (which
/// ValidSelector deliberately does not judge, so battlefield-card selectors stay as they were).
struct SpellFacts
{
    CardFacts card;
    bool colorsKnown = false;
    QStringList colors; ///< "White", "Blue", "Black", "Red", "Green"; empty means colorless
};

/// A SpellCast `ValidCard$`: comma-separated alternatives, each a ValidSelector plus colour props
/// (`Card.Red+YouCtrl`, `Card.nonBlack`, `Card.Colorless`, `Card.MultiColor`) that are split out and judged here.
class SpellFilter
{
public:
    static SpellFilter parse(const QString &text);

    /// Parts neither ValidSelector nor the colour props understand, e.g. `wasCastFromExile`.
    QStringList unsupported;
    [[nodiscard]] bool isSupported() const
    {
        return unsupported.isEmpty();
    }
    [[nodiscard]] Match matches(const SpellFacts &spell) const;

private:
    struct Alternative
    {
        ValidSelector selector;
        QStringList colorProps;
    };
    QList<Alternative> alternatives;
};

/// Fills the SpellCast half of @p spec from @p trigger (Mode$ SpellCast): ValidCard$, ValidActivatingPlayer$,
/// TriggerZones$, OptionalDecider$ and the name in Execute$. Called by TriggerSpec::parse. Anything the server cannot
/// judge is a reason in `unsupported`; with none, the trigger is offered when a matching spell is cast.
void parseSpellCast(const ScriptAbility &trigger, TriggerSpec &spec);

/// parseSpellCast plus the Execute$ lookup in @p face's SVars: sets executeAbility, or adds `svar-missing:<name>`.
TriggerSpec parseSpellCastTrigger(const CardFace &face, const ScriptAbility &trigger);

} // namespace rules

#endif
