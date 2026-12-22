// World Competition's own screens (scene 22): the menus with their scrolling schedule, the tournament's bracket, the
// league's chart and ranking. They are tables: read item by item they were a run-on list of names. This makes
// sentences of them, from what is drawn alone (no addresses). The layouts: docs/GAME.md; the rules: docs/READING.md.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sc3a::competition
{
    constexpr uint32_t kScene = 22;

    // A text as it is drawn (without its shadow), on the 640 x 448 screen.
    struct Text
    {
        std::string text;
        int font = 0; // of the text renderer (0-5), or -1 for a label (the outlined font)
        float x = 0, y = 0;
        uint32_t rgba = 0;  // alpha is the top byte
        bool taken = false; // set by read(): part of a table, or of the schedule: not to be read as it is drawn
        bool hint = false;  // set by read(): the button bar ("Match Start", "Exit")
    };

    struct Page
    {
        std::string title;              // the heading, when it is two lines ("Round 1/12, North America 1st Stage")
        std::string focus;              // what to say first: the match to come, or the part of the table shown
        std::vector<std::string> lines; // then the rest, a sentence each
        int total = -1;                 // the gold in all as it is drawn, on the bonus page
    };

    // Reads the tables among the texts of a frame of this scene. whole: the gold that the bonus page counts up to, 0 when it isn't known.
    Page read(std::vector<Text> &texts, int whole = 0);

    // Whether the text is a row of one of this scene's two menus (Start Game over Return to Title, Tournament over
    // League): rows centred and 67 pixels apart, which the general rules take for two texts.
    bool menuRow(const Text &t);
}
