#ifndef COCKATRICE_RULES_MANA_ABILITY_H
#define COCKATRICE_RULES_MANA_ABILITY_H

#include "card_script.h"

#include <QList>
#include <QString>
#include <QStringList>

/**
 * Mana abilities read from a Forge face (plan-mana-costs.md, decision 5): `AB$ Mana` lines whose `Cost$` is
 * exactly `T`, plus the intrinsic ability of each basic land subtype in `Types:`. Parsing only; the server
 * decides whether the board allows it (Blood Moon and friends) and does the tapping.
 */
namespace rules
{

struct ManaAbility
{
    QString source;                 ///< `A:3` (index into CardFace::abilities) or `basic:Forest`
    int amount = 1;                 ///< how many mana one activation adds
    QString fixed;                  ///< letters in `WUBRGC` added as written, when !choose
    bool choose = false;            ///< each of `amount` mana is chosen from `options`
    QString options;                ///< letters in `WUBRGC` to choose from (empty with commanderIdentity)
    bool commanderIdentity = false; ///< `Combo ColorIdentity`: options are the commanders' identity
    bool restricted = false;        ///< `RestrictValid$`: the mana is added unrestricted (counters carry none)
    QStringList unsupported;        ///< why the server cannot run it (`produced:Chosen`, `amount:X`, ...)

    [[nodiscard]] bool isSupported() const
    {
        return unsupported.isEmpty();
    }
};

/// The face's mana abilities in a stable order: scripted `A:` lines first, then intrinsic basic land types.
QList<ManaAbility> manaAbilities(const CardFace &face);

/// Colour letters (`WUBRG` order) of a card's colour identity: the mana cost, `Colors:` indicator and mana
/// symbols in the oracle text of every face. Empty for a colourless identity.
QString colorIdentity(const CardScript &script);

} // namespace rules

#endif
