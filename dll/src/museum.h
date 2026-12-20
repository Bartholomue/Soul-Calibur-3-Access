// The Museum (USA), from the game's own state: the Art Gallery's cursor (scene 31), and whether what it is on is locked, which the
// screen shows only as a blank tile; and the Event Viewer's (scene 11), whose box names the event. Addresses: docs/GAME.md, "Art Gallery".
#pragma once

#include <cstdint>

namespace sc3a::museum
{
    struct State
    {
        bool grid = false;    // the Art Gallery's pictures, or its movies
        bool movies = false;  // its movies: the help names the one selected, when it isn't locked
        bool viewing = false; // one picture, full screen
        bool locked = false;  // what the cursor is on
        uint32_t page = 0, pages = 0;
        uint32_t category = 0; // the gallery's: 0 Hi-Res, 1 Illustrations, 2 Background, 3 Publicity, 4 Special
        uint32_t number = 0;   // the picture's own number in it, from 1; 0 none (a movie, an empty cell)
        bool events = false;  // the Event Viewer's events
        bool bare = false;    // its panel has no picture: locked, with a box that says so, or nothing, without one
        uint32_t cell = 0;    // what the cursor is on: changes with each move
        uint32_t moves = 0;   // goes up with each move and each page
    };
    // Once a frame.
    State read(uint32_t scene);
}
