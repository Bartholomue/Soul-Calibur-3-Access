#include "quicktime.h"
#include "guest.h"
#include "settings.h"

#include <algorithm>

namespace sc3a::quicktime
{
    namespace
    {
        constexpr uint32_t kPrompt = 0x62D740, kTask = 0x588B40; // where the prompt's address is; its task's kind
        constexpr uint32_t kOff = 2;                            // its state when there is none
        constexpr uint32_t kOpening = 1;                        // its panel's state: the buttons aren't drawn yet
        constexpr uint32_t kSpeed = 0x46E5F0;                   // ticks in a frame: 1, or 2 in the endings
        constexpr float kOpen = 20.0f;                          // the panel's timer, in ticks, when the buttons are drawn and the answer counts

        // In the order they are drawn, by bit: the pictures' names are fontIcon()'s.
        constexpr const char *kButtons[] = {"all directions", "up and down", "left and right", "up", "right", "down", "left", "A", "B", "K", "G"};

        std::string names(uint32_t mask)
        {
            std::string s;
            for (size_t i = 0; i < sizeof kButtons / sizeof *kButtons; ++i)
                if ((mask & (1u << i)) != 0)
                    s += (s.empty() ? "" : " ") + std::string(kButtons[i]);
            return s;
        }
    }

    bool read(std::string &buttons, int ahead)
    {
        const float frames = static_cast<float>(std::clamp(ahead, 0, settings::kQuickTimeMost));
        buttons.clear();
        if (!guest::usaDisc())
            return false;
        const uint32_t task = guest::u32(kPrompt);
        if (!guest::isPointer(task) || guest::u32(task + 0x4C) != kTask)
            return false;
        if (guest::u32(task + 0x50) >= kOff)
            return true;
        const float speed = std::clamp(guest::f32(kSpeed), 0.5f, 2.0f);
        if (guest::u32(task + 0x64) > kOpening || guest::f32(task + 0x68) >= kOpen - frames * speed)
            buttons = names(guest::u32(task + 0x54));
        return true;
    }
}
