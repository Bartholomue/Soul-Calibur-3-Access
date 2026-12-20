#include "ring.h"
#include "guest.h"

#include <algorithm>
#include <cmath>

namespace sc3a::ring
{
    namespace
    {
        // docs/GAME.md, "The ring's edge and walls"
        constexpr uint32_t kMesh = 0x4F3260, kTriangles = 0xC, kCount = 0x1E; // the count is in the mesh's header
        constexpr uint32_t kTriangleSize = 0x40, kCorner = 0x10, kType = 0xC;
        constexpr int kMostTriangles = 4096;
        constexpr uint32_t kWall = 1, kLowWall = 5;          // the type's low three bits
        constexpr uint32_t kOpen = 12, kSlope = 13, kFar = 14; // what a wall is made of, the next five: nothing (the ring's edge), the slope under the ring, the world's end
        constexpr float kHeight = 0.5f; // the ring's floor is at 0 in every stage: at this height a wall stops a fighter, and the lowest one is still there (1.0)

        struct Point
        {
            float x, z;
        };

        void nearer(Near &best, Point from, Point a, Point b)
        {
            const float dx = b.x - a.x, dz = b.z - a.z, length = dx * dx + dz * dz;
            const float part = length < 1e-9f ? 0.0f : std::clamp(((from.x - a.x) * dx + (from.z - a.z) * dz) / length, 0.0f, 1.0f);
            const float x = a.x + part * dx - from.x, z = a.z + part * dz - from.z, distance = std::hypot(x, z);
            if (!std::isfinite(distance) || (best.found && distance >= best.distance))
                return;
            best.found = true, best.distance = distance;
            best.x = distance > 1e-4f ? x / distance : 0.0f, best.z = distance > 1e-4f ? z / distance : 0.0f;
        }
    }

    Around around(float x, float z)
    {
        Around out;
        const uint32_t header = guest::u32(kMesh), triangles = guest::u32(kMesh + kTriangles);
        if (!guest::usaDisc() || !guest::isPointer(header) || !guest::isPointer(triangles))
            return out;
        const int count = std::min<int>(guest::u16(header + kCount), kMostTriangles);
        for (int i = 0; i < count; ++i)
        {
            const uint32_t at = triangles + static_cast<uint32_t>(i) * kTriangleSize;
            const uint32_t type = guest::u32(at + kType), kind = type & 7, made = type >> 3 & 31;
            if (kind != kLowWall && (kind != kWall || made == kSlope || made == kFar))
                continue;
            // Where the triangle cuts the height: a piece of a line on the ground.
            Point cut[2] = {};
            int cuts = 0;
            for (uint32_t k = 0; k < 3; ++k)
            {
                const uint32_t a = at + k * kCorner, b = at + (k + 1) % 3 * kCorner;
                const float ay = guest::f32(a + 4), by = guest::f32(b + 4);
                if ((ay < kHeight) == (by < kHeight) || cuts == 2)
                    continue;
                const float part = (kHeight - ay) / (by - ay);
                const float ax = guest::f32(a), az = guest::f32(a + 8);
                cut[cuts++] = {ax + part * (guest::f32(b) - ax), az + part * (guest::f32(b + 8) - az)};
            }
            if (cuts == 2)
                nearer(kind == kWall && made == kOpen ? out.edge : out.wall, {x, z}, cut[0], cut[1]);
        }
        return out;
    }
}
