// The palette of Character Creation and of Standard Character Color Edit, in words: a name for each of its shades ("dark red"), with a
// letter only where several have the same one ("very pale muted red (B)"), and our list of its colours, which L3 opens (keys.cpp: its
// buttons; screen.cpp speaks what these return). Rules: docs/READING.md, "Character Creation". No game memory is read here.
#pragma once

#include <cstdint>
#include <string>

namespace sc3a::colors
{
    // A colour and its place in the palette, from 1 as the screen shows it; 0, 0 when it isn't known.
    struct Shade
    {
        uint32_t rgb = 0; // red low
        int column = 0, row = 0;
    };

    // What a colour is called, that of the palette's nearest when it isn't in it. skin: as it looks on the body.
    std::string named(uint32_t rgb, bool skin = false); // in full: "deep muted red", with a letter where the palette has several shades of that name, A the darkest, AA after Z
    std::string brief(uint32_t rgb, bool skin = false); // for a description, with how light it is at most: "red", "dark red", "very dark red"

    // The list: every colour the palette has, in groups (Red, Orange, ...), and the shades of each from dark to light: "dark red", "deep red",
    // "red". A skin tone's shades go by what they lean to. It begins on the colour at column and row.
    std::string open(int column, int row, bool skin); // "Color List. rich pink, 35, 21"
    std::string move(int step);  // up -1, down 1: another colour, round and round, in its plainest shade
    std::string group(int step); // L1 -1, R1 1: the first colour of another group, round and round: "Blue: blue, 25, 19"
    std::string shade(int step); // left -1 darker, right 1 lighter. At either end the same again
    Shade chosen();
}
