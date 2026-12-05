#ifndef SERVER_TURN_HOOKS_H
#define SERVER_TURN_HOOKS_H

#include <QList>
#include <functional>

class Server_Game;

/**
 * Ordered callback lists for the two turn seams of a game, so subsystems that need to act when a turn ends or a
 * phase begins register here instead of each editing Server_Game::setActivePlayer / setActivePhase.
 *
 * Turn-ended hooks run when the turn changes, before the new active player is announced. Phase-began hooks run
 * after the phase change is announced, with the phase left and the phase entered. Hooks run in registration order
 * and must not register further hooks. They are advisory: they never block a turn or phase change.
 */
class Server_TurnHooks
{
public:
    using TurnEndedHook = std::function<void(Server_Game &)>;
    using PhaseBeganHook = std::function<void(Server_Game &, int fromPhase, int toPhase)>;

    void addTurnEnded(TurnEndedHook hook)
    {
        turnEnded.append(std::move(hook));
    }
    void addPhaseBegan(PhaseBeganHook hook)
    {
        phaseBegan.append(std::move(hook));
    }

    void runTurnEnded(Server_Game &game) const
    {
        for (const TurnEndedHook &hook : turnEnded) {
            hook(game);
        }
    }
    void runPhaseBegan(Server_Game &game, int fromPhase, int toPhase) const
    {
        for (const PhaseBeganHook &hook : phaseBegan) {
            hook(game, fromPhase, toPhase);
        }
    }

    int turnEndedCount() const
    {
        return static_cast<int>(turnEnded.size());
    }
    int phaseBeganCount() const
    {
        return static_cast<int>(phaseBegan.size());
    }

private:
    QList<TurnEndedHook> turnEnded;
    QList<PhaseBeganHook> phaseBegan;
};

#endif
