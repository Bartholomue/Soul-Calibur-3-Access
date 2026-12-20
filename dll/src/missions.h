// Soul Arena's Mission Select (scene 47, USA), from the game's own state: which mission the cursor is on, the difficulty, and
// whether there is a mission there at all, which the screen shows only by drawing no box. Addresses: docs/GAME.md, "Mission Select".
#pragma once

#include <cstdint>
#include <string>

namespace sc3a::missions
{
    constexpr uint32_t kScene = 47;

    struct State
    {
        bool on = false;        // the state was found
        bool empty = false;     // no mission there at this difficulty
        bool details = false;   // L1's panel is open
        std::string begins;     // how its name is drawn: "MISSION 01: "
        std::string name;       // all of it, "MISSION 01: SOUL SMASH (EASY)": known as the cursor moves, 10 frames before it is drawn
        std::string difficulty; // "EASY"
        uint32_t moves = 0;     // goes up with each move of the cursor, each change of difficulty, and as the details close
    };
    // Once a frame.
    State read(uint32_t scene);
}
