// Where the game is, in words for the log: the frame, the scene by name and, in a fight, its phase. The numbers: docs/GAME.md.
#pragma once

#include <cstdint>
#include <string>

namespace sc3a::where
{
    // Once a frame, before anything is said in it.
    void frame(uint32_t frame, uint32_t scene);
    // "8 fight"; the number alone for a scene we have no name for.
    std::string scene(uint32_t scene);
    // "frame 10861, scene 8 fight, round on". Any thread.
    std::string now();
    uint32_t frameNumber();

    // The recomp's version as the game says it ("0.7.0"), and its engine's from built_from.ini beside the game, when there is one:
    // "0.7.0, engine 0.7.88".
    std::string recompVersion(const std::string &game);
}
