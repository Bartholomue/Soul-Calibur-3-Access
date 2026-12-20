// The stages' ambience (wind, water, crowds), which the game mixes at a volume of its own: silent with our Ambience option off,
// left alone with it on (docs/GAME.md, "The volume of a kind of sound").
#pragma once

namespace sc3a::ambience
{
    // Once a frame, before the game goes on. USA disc only.
    void frame(bool audible);
}
