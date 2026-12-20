// The ring of the stage being fought on: where the nearest edge to fall over is, and the nearest wall, from the game's own collision triangles
// (docs/GAME.md, "The ring's edge and walls"). Read again each time it is asked, so a stage that changes is followed. USA disc only.
#pragma once

namespace sc3a::ring
{
    // From a point to the nearest piece of one kind: how far, and which way along the ground (x, z; of length 1).
    struct Near
    {
        bool found = false;
        float distance = 0.0f, x = 0.0f, z = 0.0f;
    };
    struct Around
    {
        Near edge; // open: a fighter who is knocked over it is out of the ring
        Near wall; // solid, a low one too, which only a fighter thrown high goes over
    };
    Around around(float x, float z);
}
