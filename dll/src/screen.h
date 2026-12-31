// The screen model: what the game drew this frame as text (the text renderer's pieces and the outlined font's
// labels), made stable over frames, and what of it is said: the screen's title when it changes, the item that has
// focus when it moves, and new text (help lines, descriptions, messages) as it appears. The rules: docs/READING.md.
#pragma once

#include "host.h"

namespace sc3a::screen
{
    // The game's frame number, before anything looks at the frame, the sounds too (Contact Alert): whether a save state was loaded.
    void frameBegins(uint32_t frame);
    // Every event of the game (plugin.cpp), on its thread.
    void event(const Sc3aEvent &e);
}
