#ifndef SERVER_EFFECT_STATICS_H
#define SERVER_EFFECT_STATICS_H

#include <QList>
#include <QString>
#include <QStringList>
#include <libcockatrice/rules/card_script.h>

class Server_Card;
class Server_Game;
class Server_Player;

namespace rules
{
class CardScriptLibrary;
}

/**
 * One resolved `Effect` whose static ability lasts until end of turn (FX-S1). Kept by Server_Game as ids and the
 * SVar name only: the static's text is read from the source card's script each time a compute needs it, so nothing
 * is copied. The list is cleared by the turn-ended hook, pruned when its source or controller leaves, and read
 * by the P/T, keyword and combat-restriction computes like a permanent's `S:` lines.
 */
struct EffectStatic
{
    int controllerId = -1;   ///< who the static's "You" is: the player who resolved the Effect
    int sourcePlayerId = -1; ///< whose card made it (the spell's owner, or the trigger source's controller)
    int sourceCardId = -1;   ///< that card, wherever it is now (the graveyard once a spell has resolved)
    QStringList statics;     ///< the SVars of the source's script that hold the static lines; empty for triggers only
    QStringList replacements; ///< FX-REPL: the SVars of the source's script that hold the effect's replacement lines
    int id = -1;             ///< FX-S3: assigned by Server_Game::addEffectStatic; offered triggers name their effect by it
    QStringList triggers;    ///< FX-S3: the SVars of the source's script that hold the effect's trigger lines
    bool permanent = false;  ///< FX-S3: an emblem; kept past the end of the turn

    bool operator==(const EffectStatic &o) const
    {
        return controllerId == o.controllerId && sourcePlayerId == o.sourcePlayerId &&
               sourceCardId == o.sourceCardId && statics == o.statics && replacements == o.replacements && id == o.id && triggers == o.triggers &&
               permanent == o.permanent;
    }
};

namespace serverrules
{

/// An active effect static with its card and script resolved.
struct EffectStaticSource
{
    Server_Player *controller = nullptr;
    const Server_Card *card = nullptr;     ///< the card whose script holds the static (not on the battlefield)
    const rules::CardFace *face = nullptr; ///< its face
    rules::ScriptAbility ability;          ///< the static line, parsed (an effect naming several has one source each)
    QString description;                   ///< "Card name: what it does", for the game state
};

/// An active effect with triggers (FX-S3), its card and script resolved.
struct EffectTriggerSource
{
    int effectId = -1;
    Server_Player *controller = nullptr;
    Server_Card *card = nullptr;           ///< the card whose script holds the trigger lines
    const rules::CardFace *face = nullptr; ///< its face
    QStringList triggers;                  ///< the trigger SVars, in `Triggers$` order
    bool permanent = false;
};

/// The effects with triggers whose controller and source card are still there and whose script still has every
/// trigger SVar. Offered by offerTriggers() while they last.
QList<EffectTriggerSource> effectTriggerSources(Server_Game *game, const rules::CardScriptLibrary &library);

/// An active effect with replacement lines (FX-REPL), its card and script resolved.
struct EffectReplacementSource
{
    Server_Player *controller = nullptr;
    const Server_Card *card = nullptr;     ///< the card whose script holds the lines (not on the battlefield)
    const rules::CardFace *face = nullptr; ///< its face
    QList<rules::ScriptAbility> lines;     ///< the replacement lines, parsed
};

/// The effects with replacement lines whose controller and source card are still there and whose script still has
/// every SVar. Read by the move verdict beside the permanents' own replacement lines.
QList<EffectReplacementSource> effectReplacementSources(Server_Game *game, const rules::CardScriptLibrary &library);

/// The text shown for each active effect in the game state: statics and triggers alike.
QStringList effectDescriptions(Server_Game *game, const rules::CardScriptLibrary &library);

/// The card with @p cardId in any zone of the live player @p playerId, or nullptr.
Server_Card *findCardInAnyZone(Server_Game *game, int playerId, int cardId);

/// The game's effect statics whose controller and source card are still there and whose script still has the SVar.
/// Entries that can't be resolved are skipped (they are pruned by Server_Game::recomputeStatics).
QList<EffectStaticSource> effectStaticSources(Server_Game *game, const rules::CardScriptLibrary &library);

} // namespace serverrules

#endif
