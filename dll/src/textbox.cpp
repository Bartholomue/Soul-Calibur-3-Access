#include "textbox.h"
#include "guest.h"

namespace sc3a::textbox
{
    State state()
    {
        constexpr uint32_t kLetters = 0xC0, kDrawn = 0xE4; // how many it has (16 bits, the lines' ends among them), how many are drawn
        State s = State::None;
        if (!guest::usaDisc())
            return s;
        uint32_t t = guest::u32(guest::kRootTask);
        for (int n = 0; n < guest::kMaxTasks && guest::isPointer(t); ++n, t = guest::u32(t))
        {
            if (guest::u32(t + 0x4C) != kKind || !guest::isPointer(guest::u32(t + kWords)))
                continue;
            if (guest::u32(t + kDrawn) < guest::u16(t + kLetters))
                return State::Typing;
            s = State::Typed;
        }
        return s;
    }

    std::vector<uint32_t> scrolling()
    {
        constexpr uint32_t kScrolls = 0x584260; // its words at the same place
        std::vector<uint32_t> found;
        if (!guest::usaDisc())
            return found;
        uint32_t t = guest::u32(guest::kRootTask);
        for (int n = 0; n < guest::kMaxTasks && guest::isPointer(t); ++n, t = guest::u32(t))
            if (guest::u32(t + 0x4C) == kScrolls && guest::isPointer(guest::u32(t + kWords)))
                found.push_back(guest::u32(t + kWords));
        return found;
    }
}
