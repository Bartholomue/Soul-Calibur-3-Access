// The character and weapon select (scene 11, USA), from the game's own state: what the screen shows only as pictures.
// Addresses: docs/GAME.md, "Character select".
#pragma once

#include <cstdint>
#include <string>

namespace sc3a::select
{
    constexpr int kBonusSlot = 25;           // the panel that opens the list of bonus characters
    constexpr int kCardSlot[] = {20, 29};    // those that open the created characters of the memory card in slot 1 and 2

    // Battle Theater's two panels where the grid has no character (RANDOM, RANDOM CREATION), by their pictures.
    enum class Random
    {
        No,
        Regular,  // "RANDOM": "Regular characters will be selected at random."
        Creation, // "RANDOM CREATION": "Use a custom character with parts selected at random."
    };

    struct Player
    {
        bool choosing = false;   // moving over the characters, or (weapon >= 0) over the weapons
        int state = -1;          // the game's number for what they are doing (select.cpp), for the log
        bool done = false;       // has chosen: the name stays on the screen while the other player chooses
        bool handicap = false;   // versus: on the handicap page, after the weapon
        int slot = -1;           // the panel of the grid under the cursor: row * 10 + column
        bool emptySlot = false;  // nothing is in it
        bool noPicture = false;  // the same without the costume, which the game has not set yet on the panel the select opens on
        Random random = Random::No; // the panel is one of Battle Theater's random choices
        int weapon = -1;         // which of the character's weapons is shown, from 0; -1 when none is being chosen
        uint32_t character = 0;  // the number the game has for who holds it (looks::weapon)
        bool loaded = false;     // the weapon shown is there: not while the next one loads
        std::string effects;     // what the weapon shown does ("Health recovers gradually. ..."), once it is loaded:
                                 // empty when it has none; or that this mode has no effects
        bool panel = false;      // SELECT has opened the panel that explains the icons one at a time
        int page = 0;            // which of them it explains, from 0
    };
    struct State
    {
        bool on = false;
        Player player[2];
    };

    State read(uint32_t scene);

    // The weapon shown on Chronicles' EQUIP page: the weapon select's own task. loaded and effects as there.
    Player equipped();

    // A random panel's name, and the game's words drawn under it in three lines (USA): "" for none.
    const char *randomName(Random r);
    const char *randomWords(Random r);

    // " 1P" or " 2P" for a character's two own weapons, which have one name; nothing for another weapon.
    const char *ownWeapon(const std::string &name, int weapon);
}
