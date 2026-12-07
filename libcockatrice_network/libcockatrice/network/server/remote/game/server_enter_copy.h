#ifndef SERVER_ENTER_COPY_H
#define SERVER_ENTER_COPY_H

#include <QStringList>
#include <libcockatrice/protocol/pb/response.pb.h>

class GameEventStorage;
class Server_Game;
struct PendingResolve;

/**
 * Cards that enter the battlefield "as a copy" (ETB-COPY): `K:ETBReplacement:Copy:<SVar>[:Optional]` with a plain
 * `DB$ Clone | Choices$ <selector>` SVar (rules::EtbCopySpec). Generic: no card name is looked at.
 *
 * After a command that moved cards onto a battlefield (a hand move, or a resolve that put one there) the controller of
 * each such card is asked, with a PICK_CARDS prompt (min 0 when the replacement is optional), which permanent to copy.
 * The answer makes the card a copy (Server_Card::copyOf, the COPY-S1b code), with the exceptions the replacement lists
 * (AddTypes, AddKeywords, SetPower/SetToughness: ETB-CLONE-MODS, CR 707.9), before its enters triggers are offered and
 * before the state-based pass trusts its power and toughness, so a printed 0/0 shows the copied P/T. The copy is one
 * undo unit (a ResolveRecord with no spell).
 *
 * Stays manual, with a RESOLVE_REFUSED notice giving the reason: a variant the parser can't read (mandatory with a
 * zone, Duration, a name or ability change, a sub-ability, a choice outside the battlefield), a permanent the server can't copy (a
 * token, a copy, face down, no script) among the choices, another question already open, or a second such card entering
 * in the same command. Nothing here runs in a game with automation off.
 */

/// Asks for the copy of each card that entered the battlefield during the command being processed. Call after the
/// move and before applyEnterReplacements and offerTriggers.
void offerEnterCopies(Server_Game *game, GameEventStorage &ges);

/// Applies the answer to an enter-copy prompt (@p pending.enterCopy): @p keys is empty when the player declined.
Response::ResponseCode answerEnterCopy(Server_Game *game,
                                       const PendingResolve &pending,
                                       const QStringList &keys,
                                       GameEventStorage &ges);

#endif
