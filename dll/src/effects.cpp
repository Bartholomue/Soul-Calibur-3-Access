#include "effects.h"
#include "guest.h"

#include <algorithm>
#include <iterator>
#include <tuple>
#include <vector>

namespace sc3a::effects
{
    namespace
    {
        // The weapons' special effects by number, in the words of the panel SELECT opens (the game's, in its text data).
        constexpr const char *kEffects[] = {
            "Increase weapon reach.",
            "Increase attack power.",
            "Increase defense power.",
            "Increase attack pushback force.",
            "Health recovers gradually.",
            "Some attacks become Counters.",
            "Some Counters will have no effect.",
            "Penetrate your opponent's guard and inflict damage.",
            "Recover some health from opponent after inflicting damage.",
            "Health increases while guarding enemy attacks.",
            "Recover health every time you attack.",
            "Automatically Guard Impact some attacks.",
            "Guard Impacts become easier to perform.",
            "Guard Impacts will damage your opponent.",
            "Recover health when successfully Guard Impacting.",
            "Automatically Guard Break some attacks.",
            "Automatically dodge some throw attacks.",
            "Avoid some Ring Outs.",
            "Attack power increases as time passes.",
            "Change weapon hit SE to special SE.",
            "Decrease weapon reach.",
            "Decrease attack power.",
            "Decrease defense power.",
            "Decrease attack pushback force.",
            "Health decreases gradually.",
            "Health decreases while guarding enemy attacks.",
            "Health decreases every time you attack.",
        };
        constexpr uint32_t kIconTask = 0x57E958; // a sprite: its picture at +0x68, its place at +0x70 and +0x74
    }

    void add(std::string &text, uint32_t effect)
    {
        if (effect < std::size(kEffects))
            text += (text.empty() ? "" : " ") + std::string(kEffects[effect]);
    }

    std::string inShop()
    {
        if (!guest::usaDisc())
            return {};
        std::vector<std::tuple<float, float, uint32_t>> icons; // y, x, effect
        uint32_t t = guest::u32(guest::kRootTask);
        for (int n = 0; n < guest::kMaxTasks && guest::isPointer(t); ++n, t = guest::u32(t))
        {
            const float x = guest::f32(t + 0x70), y = guest::f32(t + 0x74);
            if (guest::u32(t + 0x4C) == kIconTask && x >= 460.0f && x <= 640.0f && y >= 290.0f && y <= 360.0f)
                icons.emplace_back(y, x, guest::u32(t + 0x68) & 0xFFu); // the first has 0x20100 added
        }
        std::sort(icons.begin(), icons.end());
        std::string text;
        for (const auto &icon : icons)
            add(text, std::get<2>(icon));
        return text;
    }
}
