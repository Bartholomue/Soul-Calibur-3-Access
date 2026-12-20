// Plays our own sounds (tones.h) through Windows, on a thread of its own: straight to the device the player uses, beside the
// game's sound, which waits in a longer queue. Open only while something may have to be heard, so that nothing waits for a device to start.
#pragma once

#include "tones.h"

namespace sc3a::player
{
    // Once, as the game starts: the sounds are made then, on the player's own thread, and kept in memory. Nothing in the tests.
    void start();

    // Once a frame: whether sounds may be needed soon (a match is on, or our menu). Opens the device, or lets it go.
    void want(bool open);

    // Now. volume: 0 to 15, as the game's own (settings.h). Nothing without a device.
    void play(int tone, tones::Place place, int volume);

    // Every frame, for each sound that goes on (tones::RingEdge, tones::Wall): from where, and how loud (1: as an attack at 12; 0: not now).
    // Not told for a fifth of a second, as when the game stands still, it fades by itself.
    void loop(int tone, tones::Place place, float level);

    // As the game closes.
    void stop();
}
