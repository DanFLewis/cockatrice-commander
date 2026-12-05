#include "game/server_turn_hooks.h"

#include <QList>
#include <gtest/gtest.h>

TEST(TurnHooks, TurnEndedHooksRunInRegistrationOrder)
{
    Server_TurnHooks hooks;
    QList<int> order;
    hooks.addTurnEnded([&](Server_Game &) { order.append(1); });
    hooks.addTurnEnded([&](Server_Game &) { order.append(2); });
    hooks.addTurnEnded([&](Server_Game &) { order.append(3); });
    EXPECT_EQ(hooks.turnEndedCount(), 3);

    Server_Game *none = nullptr;
    hooks.runTurnEnded(*none);
    EXPECT_EQ(order, (QList<int>{1, 2, 3}));
    hooks.runTurnEnded(*none);
    EXPECT_EQ(order.size(), 6);
}

TEST(TurnHooks, PhaseBeganHooksGetBothPhasesInOrder)
{
    Server_TurnHooks hooks;
    QList<int> seen;
    hooks.addPhaseBegan([&](Server_Game &, int from, int to) { seen << 10 + from << 20 + to; });
    hooks.addPhaseBegan([&](Server_Game &, int, int) { seen << 99; });

    Server_Game *none = nullptr;
    hooks.runPhaseBegan(*none, 2, 4);
    EXPECT_EQ(seen, (QList<int>{12, 24, 99}));
}

TEST(TurnHooks, EmptyListsAreHarmlessAndIndependent)
{
    Server_TurnHooks hooks;
    Server_Game *none = nullptr;
    hooks.runTurnEnded(*none);
    hooks.runPhaseBegan(*none, -1, 0);

    int turns = 0;
    hooks.addTurnEnded([&](Server_Game &) { ++turns; });
    hooks.runPhaseBegan(*none, 0, 1);
    EXPECT_EQ(turns, 0);
    EXPECT_EQ(hooks.phaseBeganCount(), 0);
}
