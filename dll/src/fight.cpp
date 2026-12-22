#include "fight.h"
#include "chronicles.h"
#include "guest.h"

#include <algorithm>
#include <cmath>

namespace sc3a::fight
{
    namespace
    {
        constexpr uint32_t kTitleScene = 6, kOpeningScene = 12;
        constexpr uint32_t kStyle = 0x2120; // in a fighter's block

        // Whether the fight in this scene came by itself, from the title screen.
        bool demo(uint32_t scene)
        {
            static uint32_t last = ~0u;
            static bool came = false;
            if (scene != last)
            {
                came = scene == guest::kFightScene && (last == kTitleScene || last == kOpeningScene);
                last = scene;
            }
            return came;
        }

        // A round announced, on, over, replayed, won; the next one set up.
        bool rounds(uint32_t phase) { return (phase >= 1 && phase <= 5) || phase == 0xA; }
    }

    bool inForce(uint32_t rule)
    {
        constexpr uint32_t kInForce = 0x53F060, kMost = 10;
        if (!guest::usaDisc())
            return false;
        for (uint32_t i = 0; i < kMost; ++i)
            if (guest::u32(kInForce + i * 4) == rule)
                return true;
        return false;
    }

    bool on(uint32_t scene, bool prompt, bool result)
    {
        const bool fromTitle = demo(scene);
        const bool running = chronicles::timeRuns();
        if (prompt && !fromTitle)
            return true;
        if (scene == chronicles::kScene)
            return running;
        const uint32_t at = guest::g_host.addr_fight_phase;
        if (scene != guest::kFightScene || fromTitle || result || at == 0 || guest::u32(at + guest::kPause) != 0)
            return false;
        // Not before the first round, the Tutorial's menus, CONTINUE?, after the match, a story
        return rounds(guest::u32(at));
    }

    bool match(uint32_t scene)
    {
        const uint32_t at = guest::g_host.addr_fight_phase;
        return scene == guest::kFightScene && !demo(scene) && at != 0 && guest::usaDisc() && rounds(guest::u32(at));
    }

    bool demonstration(uint32_t scene) { return demo(scene); }

    bool prompts(uint32_t scene)
    {
        const uint32_t at = guest::g_host.addr_fight_phase;
        return scene != guest::kFightScene || at == 0 || (!rounds(guest::u32(at)) && !tutorialMenus(scene));
    }

    bool tutorialMenus(uint32_t scene)
    {
        constexpr uint32_t kTutorialMenus = 0x1B;
        const uint32_t at = guest::g_host.addr_fight_phase;
        return scene == guest::kFightScene && at != 0 && guest::u32(at) == kTutorialMenus;
    }

    bool lesson(uint32_t scene)
    {
        constexpr uint32_t kLesson = 0x57E6E8, kStep = 0x62, kResult = 0xA; // docs/GAME.md, "The Tutorial's lessons"
        const uint32_t at = guest::g_host.addr_fight_phase;
        if (scene != guest::kFightScene || !guest::usaDisc() || at == 0 || !rounds(guest::u32(at))) // (not its menus)
            return false;
        uint32_t t = guest::u32(guest::kRootTask);
        for (int n = 0; n < guest::kMaxTasks && guest::isPointer(t); ++n, t = guest::u32(t))
            if (guest::u32(t + 0x4C) == kLesson)
                return guest::u16(t + kStep) < kResult;
        return false;
    }

    int health(int side)
    {
        const float h = guest::f32(guest::fighter(side) + guest::kHealth);
        if (!(h > 0.0f)) // (not a number too)
            return 0;
        return std::max(1, static_cast<int>(std::lround(std::min(h, 10000.0f)))); // standing: never 0
    }

    uint32_t style(int side) { return guest::u32(guest::fighter(side) + kStyle) & 0xFFFF; }

    uint32_t discipline(int side) { return guest::u32(guest::fighter(side) + kStyle) >> 16; }
}
