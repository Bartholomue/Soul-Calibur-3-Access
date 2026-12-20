// Quick-time events (USA), from the game's own state: the buttons of a prompt, as many frames before they are drawn as the player
// chose (Quick Time Handicap, 0 to 8, 0 by default), and no sooner. That is for the time it takes to hear a word: more than 8 would be
// an advantage over a player who sees them (the user's rule, 2026-12-13; the choice theirs since 2026-12-17, none by default since 2026-12-20).
// Addresses: docs/GAME.md, "Quick-time prompt".
#pragma once

#include <string>

namespace sc3a::quicktime
{
    // Once a frame. False when the game's prompt wasn't found (another disc): then only what is drawn tells. buttons: the ones to
    // press now or in a moment ("right G"), empty without a prompt. ahead: the frames before they are drawn (0 to 8).
    bool read(std::string &buttons, int ahead = 0);
}
