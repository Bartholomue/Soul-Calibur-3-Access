// The stages' ambience (wind, water, crowds), which the game mixes at a volume of its own: at the level of our Ambience option,
// and left alone at its default, 12, which is the game's own (docs/GAME.md, "The volume of a kind of sound").
#pragma once

namespace sc3a::ambience
{
    // Once a frame, before the game goes on. volume: 0 (silent) to 15. USA disc only.
    void frame(int volume);
}
