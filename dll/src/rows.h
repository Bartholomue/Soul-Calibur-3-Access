// The row selected in the game's own lists, from its state in RAM (USA): known a frame after the press, however the rows blink.
// The menus of Mode Select and all that are made as they are,
// Chronicles' own menu, the windows of the pause menu (Practice's settings, a window over another) and of Options, the Tutorial's
// courses and lessons, and Chronicles' briefing: its units, the Unit Menu, UNIT TYPE, EQUIP's lists and its questions.
// Addresses: docs/GAME.md, "The menus", "The pause menu's windows", "The briefing's lists". Rules: docs/READING.md.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sc3a::rows
{
    struct List
    {
        std::vector<std::string> rows; // from the top; a window of the pause menu has its heading first
        int selected = -1;             // which of them; -1 when there is no such list
        enum Kind
        {
            Menu,
            Window,
            Box,  // of the briefing, over its units
            Units // the briefing's: no words, only where the row selected is
        } kind = Menu;
        float x = 0, y = 0; // a menu's and the units': where the row selected is, its left edge or its middle
        int place = -1;     // the units': which of all of them the row selected is, those scrolled off counted
    };

    constexpr float kUnitWide = 300.0f, kUnitHigh = 32.0f;

    // The window on top, the briefing's lists, and the menus that have the cursor: a page can be open over a menu that is still there.
    std::vector<List> read(uint32_t scene);
}
