// Our own keys: what each button press of this PC's players does, and what of it the game gets to see. The settings menu opens
// when SELECT is held alone for 90 frames: SELECT is the game's all the while, so START+SELECT and the game's own SELECT work as
// ever. The context key (R3) works on release, so that holding it can send it to the game instead; so does L3 on Chronicles' map, for
// what is there and around it (R3: how it is, and who of the other side is near). SELECT and R3 held together are the recomp's (its settings window, after a second): neither does anything of ours. In a match, paused or not, L3 and R3 ask for the fighters' health. While our menu is open nothing reaches the game, and only the controller that opened it works it. Rules: docs/READING.md, "Our keys".
//
// It only decides: screen.cpp takes the events once a frame, speaks and describes. No game memory is read here, so
// tests/settings_test.cpp can play it.
#pragma once

#include "host.h"

#include <cstdint>
#include <vector>

namespace sc3a::keys
{
    constexpr int kPlayers = 2;
    constexpr uint32_t kSettingsButton = SC3A_PAD_SELECT, kContextButton = SC3A_PAD_R3, kPositionButton = SC3A_PAD_L3;
    constexpr uint32_t kHealthButtons[2] = {SC3A_PAD_L3, SC3A_PAD_R3}; // player 1's health, player 2's
    constexpr uint32_t kOpenHold = 90;   // frames SELECT is held alone to open the settings menu
    constexpr uint32_t kHold = 60;       // frames: the context key, or L3 on the map, held this long is the game's
    constexpr uint32_t kPassthrough = 4; // frames the game then sees it pressed for

    enum class What
    {
        Press,    // any button newly pressed
        Open,     // the settings menu has opened
        Close,    // it has closed: a key
        Cut,      // it has closed: a quick-time prompt has started
        Up, Down, Left, Right, PageLeft, PageRight, Describe, // in the menu
        Lower, Raise, // in the menu: Cross or Square, Circle or Triangle
        Context,  // the context key, with the menu closed
        Position, // L3 on Chronicles' map, with the menu closed
        Health,   // L3 or R3 in a match: side is whose health
    };
    struct Event
    {
        What what;
        int player;
        int side = 0; // Health: 0 player 1's fighter, 1 player 2's
    };

    // A pad's state on its way to the game, which gets what is left of it. Called for every read, several times a frame.
    void pad(Sc3aPad &pad);

    // Once a frame. fighting: the context key is the game's (the settings open all the same). prompt: a quick-time prompt is on,
    // and the menu, if open, closes as it begins. context: the
    // context key is ours all the same (Chronicles' map while time runs, where the game does nothing with R3). match: a match
    // is on, paused or not: L3 and R3 ask for the health, whoever presses them. map: Chronicles' map is open with nothing over it, and L3 is ours.
    void frame(bool fighting, bool context = false, bool match = false, bool prompt = false, bool map = false);

    // Once a frame: whether time is held on Chronicles' map (chronicles::hold()). The game doesn't look at Cross or START then, so what is pressed but L1, R1 and
    // our own keys is kept until it isn't held any more, a short press too, and goes to the game then.
    void hold(bool on);
    // Whether such a button has been pressed since the hold began, or a stick pushed (which goes to the game at once).
    bool letGo();

    bool menuOpen();

    // What has happened since the last call, in order.
    std::vector<Event> events();

    void reset(); // for the tests
}
