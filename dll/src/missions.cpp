#include "missions.h"
#include "guest.h"

#include <cstdio>

namespace sc3a::missions
{
    namespace
    {
        constexpr uint32_t kScene = 47, kTask = 0x589260; // the task, by the word at +0x4C
        constexpr const char *kDifficulties[] = {"EASY", "NORMAL", "HARD"};
        // The box of a mission is made the frame after a move, so for one frame there is none.
        constexpr int kNoBox = 2;
        // The box's text, "...$sMISSION 01\nSOUL SMASH (EASY)\n...": written in the frame the cursor moves. Where there is no mission it
        // stays the one before, so it counts only with the number and the difficulty of the cursor.
        constexpr uint32_t kBoxText = 0xC1A01C;

        std::string boxName(int mission, const std::string &difficulty)
        {
            const std::string text = guest::text(kBoxText, 128);
            char number[16];
            std::snprintf(number, sizeof number, "MISSION %02d", mission + 1);
            const size_t at = text.find(std::string(number) + "\n");
            if (at == std::string::npos)
                return {};
            const size_t begin = at + std::string(number).size() + 1, end = text.find('\n', begin);
            if (end == std::string::npos)
                return {};
            const std::string name = text.substr(begin, end - begin), last = " (" + difficulty + ")";
            if (name.size() <= last.size() || name.compare(name.size() - last.size(), last.size(), last) != 0)
                return {};
            return std::string(number) + ": " + name;
        }
    }

    State read(uint32_t scene)
    {
        static int mission = -1, difficulty = -1, without = 0;
        static bool details = false;
        static uint32_t moves = 0;
        State s;
        if (scene == kScene && guest::usaDisc())
        {
            uint32_t t = guest::u32(guest::kRootTask);
            for (int n = 0; n < guest::kMaxTasks && guest::isPointer(t) && !s.on; ++n, t = guest::u32(t))
            {
                if (guest::u32(t + 0x4C) != kTask)
                    continue;
                const int m = guest::u8(t + 0xD4), d = guest::u8(t + 0xD5);
                if (m >= 99 || d >= 3)
                    break;
                s.on = true;
                s.details = guest::u8(t + 0xCE) != 0;
                if (m != mission || d != difficulty || (details && !s.details))
                    ++moves, without = 0;
                mission = m, difficulty = d, details = s.details;
                without = guest::u32(t + 0x50) == 0 && !s.details ? without + 1 : 0;
                s.empty = without >= kNoBox;
                char begins[16];
                std::snprintf(begins, sizeof begins, "MISSION %02d: ", m + 1);
                s.begins = begins;
                s.difficulty = kDifficulties[d];
                s.name = boxName(m, s.difficulty);
            }
        }
        if (!s.on)
            mission = difficulty = -1, without = 0, details = false;
        s.moves = moves;
        return s;
    }
}
