// The fight's sounds (docs/READING.md, "The fight's sounds"): each attack as it begins, by its height and kind, crouching and standing up, a fighter's
// health as it falls past a step, Blast Chase's bomb, and where a fighter is, all from where the fighter is on the screen; and the ring's edge and the walls near one.
// And two of Chronicles' map: units that meet, and a stronghold of ours attacked (chronicles::contact()). USA disc only.
#pragma once

#include "tones.h"

#include <cstdint>

namespace sc3a::cues
{
    // Once a frame, in every scene.
    void frame(uint32_t scene);

    // Where a fighter is (side 0: player 1's): with the health that L3 and R3 say.
    void ping(int side);
    int pingOf(float share); // the ping of what is left of a fighter's health, 0 to 1

    // One played from our menu. Nothing at volume 0.
    void sample(int tone, tones::Place place, int volume);

    // The tone of an attack's record (docs/GAME.md, "A fighter's attack"); -1: it hits nobody.
    int toneOf(uint16_t whom, uint16_t how);
    // The tone for a fighter's health after it fell from one share of the whole to another (1: all), -1 for none: the lowest step passed.
    int toneOf(float before, float after);

    // A fighter's place, from both fighters' in the game's 3D view.
    struct Seen
    {
        float x = 0.0f, depth = 0.0f; // across the screen (-1 to 1), and how far from the camera
        bool ok = false;
    };
    tones::Place place(const Seen &fighter, const Seen &other, float apart);

    // From how far one character's grab catches another (their numbers, fight::style()), in metres from fighter to fighter as the button is pressed.
    float grabReach(uint32_t one, uint32_t other);

    // The ring's edge or a wall: how loud from this far (0 to 1), and its place, from the way to it along the ground and the camera's.
    float loudnessAt(float distance);
    tones::Place placeAlong(float x, float z, const float (&right)[2], const float (&ahead)[2]);
}
