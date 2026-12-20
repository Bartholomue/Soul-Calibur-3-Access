#include "testing.h"

#include "guest.h"
#include "log.h"

#include <cstdlib>

namespace sc3a::testing
{
    namespace
    {
        // The fighters' health (USA): 240 at the start of a round.
        // Below 0 while the round is on (the fight's phase is 2), the game knocks them out the next frame. At 0 they fight on.
        constexpr uint32_t kRoundOn = 2;
        constexpr int kFirst = 60; // frames of the round first, for "FIGHT!!" to be drawn and said as in a real one

        int g_out = 0; // the player knocked out: 1 or 2
        bool g_wide = false;
        int g_mission = -1; // for every stronghold

        bool on(const char *name)
        {
            const char *v = std::getenv(name);
            return v != nullptr && *v == '1';
        }
    }

    bool attach()
    {
        if (const char *v = std::getenv("SC3_ACCESS_TEST_KO"); v != nullptr && (*v == '1' || *v == '2') && guest::usaDisc())
            g_out = *v - '0';
        g_wide = on("SC3_ACCESS_TEST_WIDE");
        if (g_out != 0)
            log::line("TEST: player %d is knocked out as each round starts (SC3_ACCESS_TEST_KO)", g_out);
        if (const char *v = std::getenv("SC3_ACCESS_TEST_MISSION"); v != nullptr && *v >= '0' && *v <= '9' && guest::usaDisc())
            g_mission = std::atoi(v);
        if (g_mission >= 0)
            log::line("TEST: every stronghold has mission %d (SC3_ACCESS_TEST_MISSION)", g_mission);
        if (g_wide)
            log::line("TEST: the game is held in 16:9 (SC3_ACCESS_TEST_WIDE)");
        return g_out != 0 || g_wide || g_mission >= 0;
    }

    void frame()
    {
        if (g_wide)
            if (const uint32_t mode = guest::u32(guest::g_host.addr_screen_mode); guest::isPointer(mode))
                guest::write<uint32_t>(mode + 0x50, 1);
        // The strongholds (docs/GAME.md): the number is in the node of each.
        constexpr uint32_t kBases = 0x538374, kBaseSize = 0x4C, kMaxBases = 20, kChronicles = 44;
        if (g_mission >= 0 && guest::u32(guest::g_host.addr_scene) == kChronicles)
            for (uint32_t i = 0; i < kMaxBases; ++i)
            {
                const uint32_t node = guest::u32(kBases + i * kBaseSize);
                const uint8_t kind = guest::u8(node + 2);
                if (!guest::isPointer(node) || (kind != 1 && kind != 2))
                    break;
                guest::write<uint16_t>(node + 0x2A, static_cast<uint16_t>(g_mission));
            }
        static int round = 0; // frames it has been on
        const bool isOn = guest::u32(guest::g_host.addr_scene) == guest::kFightScene && guest::u32(guest::g_host.addr_fight_phase) == kRoundOn;
        round = isOn ? round + 1 : 0;
        if (g_out == 0 || round <= kFirst)
            return;
        const uint32_t at = guest::fighter(g_out - 1) + guest::kHealth;
        const float max = guest::f32(at - 4), hp = guest::f32(at);
        if (max >= 1.0f && max <= 1000.0f && hp > 0.0f && hp <= max) // a fighter's block, not something else
            guest::write(at, -1.0f);
    }
}
