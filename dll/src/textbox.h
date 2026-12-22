// The game's box of words that types itself, a letter every other frame: the Tutorial's trainer, the Shop's keeper. Whether it is still
// typing, from the game's state (docs/GAME.md, "Boxes that type"), so that nothing waits longer than the typing does. USA disc.
#pragma once

#include <cstdint>
#include <vector>

namespace sc3a::textbox
{
    constexpr uint32_t kKind = 0x5853E8, kWords = 0xC4; // the box's task, and in it the address of its words

    // None: no such box on the screen, or it can't be known. Typed: all of its letters are drawn.
    enum class State { None, Typing, Typed };
    State state();

    // The addresses of the whole texts of the boxes that scroll (a story's page, a term of the Glossary), of which a few lines are drawn.
    std::vector<uint32_t> scrolling();
}
