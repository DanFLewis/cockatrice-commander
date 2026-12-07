#ifndef SERVER_EXILE_LINKS_H
#define SERVER_EXILE_LINKS_H

class GameEventStorage;
class Server_Game;

/// CHANGEZONE-DURATION: cards exiled with `Duration$ UntilHostLeavesPlay` (an O-Ring). The link is an EffectStatic
/// entry marked exileLink (server_effect_statics.h); this is the other half.
namespace exilelinks
{

/// Returns every linked card whose host has left every battlefield to the battlefield under its owner's control, as a
/// new object, in one undoable record (a "state-based action" record, like the zero-toughness moves). Offers the
/// returned cards' enter triggers. Does nothing unless the game automates card effects. Called after each command.
void returnOrphaned(Server_Game *game, GameEventStorage &ges);

} // namespace exilelinks

#endif
