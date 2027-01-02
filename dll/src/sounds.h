// The game's own menu sounds, for our settings menu: the game plays them itself, as plugin.cpp asks it to, at its SE
// VOLUME. Which sound is which, and how that was found: docs/GAME.md, "The system sounds". USA disc only.
#pragma once

#include "host.h"

namespace sc3a::sounds
{
    // As the game's Options menu uses them, but for Page, which is a costume changed with L1 or R1 at the character select.
    enum Sound
    {
        Cursor = 1,
        Value = 2,
        Confirm = 3, // as in Mode Select
        Open = 14,
        Close = 15,
        Page = 16,
    };

    // At this frame's end, unless UI Sounds is off. (In a transcript: "-- sound 1".)
    void play(Sound sound);

    // The next one to play, for plugin.cpp; false: none.
    bool next(Sc3aCall &call);
}
