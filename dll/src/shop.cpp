#include "shop.h"
#include "guest.h"
#include "textbox.h"

#include <cctype>

namespace sc3a::shop
{
    namespace
    {
        constexpr uint32_t kShop = 0x5893B0; // the counter's task: +0x6C the item, +0x79 the counter, +0x82 the tab,
                                             // +0x89, +0x8A and +0x8B the row in each of the items' three lists, +0x91 8 in a list or its question (the item stays behind in the menu)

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
        for (const uint32_t t : guest::tasks())
        {
            const uint32_t kind = guest::u32(t + 0x4C);
            if (const uint32_t words = guest::u32(t + textbox::kWords); kind == textbox::kKind && guest::isPointer(words)) // the keeper's box
                s.keeper = oneLine(guest::text(words));
            if (kind != kShop)
                continue;
            const uint8_t counter = guest::u8(t + 0x79), tab = guest::u8(t + 0x82);
            if (counter > 2)
                continue;
            s.known = true;
            s.counter = static_cast<Counter>(counter);
            if (guest::u8(t + 0x91) == 8)
            {
                s.item = static_cast<int32_t>(guest::u32(t + 0x6C));
                if (s.counter == Counter::Items && tab < 3)
                    s.row = guest::u8(t + 0x89 + tab);
            }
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
