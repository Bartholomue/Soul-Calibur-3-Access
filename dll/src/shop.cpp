#include "shop.h"
#include "guest.h"

#include <cctype>

namespace sc3a::shop
{
    namespace
    {
        constexpr uint32_t kShop = 0x5893B0; // the counter's task: +0x6C the item, +0x79 the counter, +0x82 the tab,
                                             // +0x91 8 in a list or its question (the item stays behind in the menu)
        constexpr uint32_t kBox = 0x5853E8;  // the keeper's words: +0xC4 all of them

        // The Armor Shop's tabs, seen in what they list and in their pictures: a chest, legs, a helmet, then a woman's.
        const char *const kArmorTabs[] = {"Men, upper body", "Men, lower body", "Men, head",
                                          "Women, upper body", "Women, lower body", "Women, head"};

        std::string oneLine(const std::string &raw)
        {
            std::string s;
            for (const char c : raw)
                if (c != '\n' && c != '\r' && c != ' ')
                    s += c;
                else if (!s.empty() && s.back() != ' ')
                    s += ' ';
            while (!s.empty() && s.back() == ' ')
                s.pop_back();
            return s;
        }
    }

    State read(uint32_t scene)
    {
        State s;
        if (scene != kScene || !guest::usaDisc())
            return s;
        uint32_t t = guest::u32(guest::kRootTask);
        for (int n = 0; n < guest::kMaxTasks && guest::isPointer(t); ++n, t = guest::u32(t))
        {
            const uint32_t kind = guest::u32(t + 0x4C);
            if (kind == kBox && guest::isPointer(guest::u32(t + 0xC4)))
                s.keeper = oneLine(guest::text(guest::u32(t + 0xC4)));
            if (kind != kShop)
                continue;
            const uint8_t counter = guest::u8(t + 0x79), tab = guest::u8(t + 0x82);
            if (counter > 2)
                continue;
            s.known = true;
            s.counter = static_cast<Counter>(counter);
            if (guest::u8(t + 0x91) == 8)
                s.item = static_cast<int32_t>(guest::u32(t + 0x6C));
            if (s.counter == Counter::Armor && s.item >= 0 && tab < 6)
                s.tab = kArmorTabs[tab];
        }
        return s;
    }

    bool startsWith(const std::string &keeper, const std::string &drawn)
    {
        size_t k = 0;
        for (const char c : drawn)
        {
            if (std::isspace(static_cast<unsigned char>(c)))
                continue;
            while (k < keeper.size() && keeper[k] == ' ')
                ++k;
            if (k == keeper.size() || keeper[k++] != c)
                return false;
        }
        return true;
    }
}
