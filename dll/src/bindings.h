// Which keys and controls the player has given the game's buttons in the engine (its input.ini, written by its F2
// window), as words: "F, L3". The engine's format and defaults: docs/GAME.md, "The pads".
#pragma once

#include <cstdint>
#include <string>

namespace sc3a::bindings
{
    // Not a button of the game's, but bound in the same way: the engine's settings window (F2 opens it too, always).
    constexpr uint32_t kSettingsWindow = 1u << 16;

    // Any thread may call these.

    // Reads the file if it has changed since the last call.
    void refresh();

    // What is assigned to a button of player 1 (SC3A_PAD_*): the keyboard's, then the controller's: "X or Space, Cross".
    // "" when nothing is.
    std::string words(uint32_t button);

    // The controller's alone ("SELECT"), or the keyboard's when the controller has none.
    std::string control(uint32_t button);

    // Whether SELECT and R3 held together open the engine's settings window (hold_settings; on unless the player turned it off).
    bool holdOpensSettings();

    // One binding of input.ini ("key:LEFT_SHIFT", "pad:LEFT_THUMB") in words, "" when not understood.
    std::string spoken(const std::string &binding);
}
