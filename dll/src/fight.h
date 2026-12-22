// Whether the player is actively fighting: from the start of the first round until the match ends, not in a pause menu nor
// on a result screen; and the two other moments the game doesn't wait for the player, Chronicles' map while time runs and
// a quick-time prompt. Our keys are the game's then, but for
// the context key on the map (docs/READING.md, "Our keys"). And the fighters' health, for L3 and R3 in a match.
#pragma once

#include <cstdint>

namespace sc3a::fight
{
    // Once a frame. prompt: one is on the screen. result: a result page is ("MISSION RESULT").
    bool on(uint32_t scene, bool prompt, bool result);

    // A match is on, paused or not, from the first round's announcement to the last's winner (USA; not the title screen's demo):
    // L3 and R3 say the health then.
    bool match(uint32_t scene);

    // The title screen's demo fight, which comes by itself.
    bool demonstration(uint32_t scene);

    // Whether buttons drawn at the top of the screen can be a quick-time prompt: not while a round or a lesson of the Tutorial is on, nor in its
    // menus (its trainer's words have such pictures).
    bool prompts(uint32_t scene);

    // The Tutorial's courses and lessons are on the screen.
    bool tutorialMenus(uint32_t scene);

    // A lesson of the Tutorial is on, from its first words to the end of the try: the words in font 0 are the trainer's, or the task's. USA only.
    bool lesson(uint32_t scene);

    // A fighter's health (side 0: player 1's, the left bar; 1: player 2's), rounded: 240 at the start of a usual round. 0 when
    // none is left; never 0 while some is.
    int health(int side);
    // The fighter's discipline: the game's number for a character (looks::characterName), a created one's being its discipline's.
    uint32_t style(int side);
    // Whose weapon and moves they fight with: their own number, but for one who changes it from round to round (Olcadan).
    uint32_t discipline(int side);

    // Whether the fight is under a special rule (POISON, QUAKE: a stronghold's mission, a mission of Soul Arena), by the game's number for it
    // (docs/GAME.md, "In the battle"). USA only.
    constexpr uint32_t kQuake = 0x32;
    bool inForce(uint32_t rule);
}
