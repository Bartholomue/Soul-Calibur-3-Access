// Switches for testing only, each off unless its environment variable is set:
//
//   SC3_ACCESS_TEST_KO=2      the opponent is knocked out as each round starts, with no hit (1: the player is): for reaching
//                             story branches, results and later episodes in tests. USA disc only (the address in
//                             testing.cpp). A fight with real hits: the recomp's own cheats (docs/TESTING.md).
//   SC3_ACCESS_TEST_MISSION=13 every stronghold of Chronicles of the Sword has this mission (docs/GAME.md: 0 to 104). USA disc.
//   SC3_ACCESS_TEST_WIDE=1    the game is held in its 16:9 setting, which places what it draws elsewhere: every route must
//                             say the same with it.
#pragma once

namespace sc3a::testing
{
    // False when no test switch is set (then frame() is never called).
    bool attach();
    void frame();
}
