// The weapons' special effects, which the game shows as icons: their words, and those the Shop shows (USA). The weapon
// select has its own list (select.cpp). Addresses: docs/GAME.md, "Character select" and "The Shop".
#pragma once

#include <cstdint>
#include <string>

namespace sc3a::effects
{
    // Adds what the effect does, as one more sentence. A number that is not an effect adds nothing.
    void add(std::string &text, uint32_t effect);

    // The effects of the weapon selected in the Shop's list, from the icons under "Special Effects"; empty for none.
    std::string inShop();
}
