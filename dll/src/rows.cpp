#include "rows.h"
#include "chronicles.h"
#include "guest.h"

#include <utility>

namespace sc3a::rows
{
    using guest::u32;

    namespace
    {
        // The windows: the one on top (a task) at +4, how many are open at +0xE8. A window's task has the row selected at +0x58 (a pause
        // menu's heading is row 0), and at +0xDC what it is made of: its rows at +0x70, how many at +0x74.
        constexpr uint32_t kWindows = 0x529E40, kRowSize = 0x20, kMaxRows = 32;
        // A row's words: the number of a text at +8, the text group in the high byte. The groups of the English texts, by number.
        constexpr uint32_t kTextGroups = 0x4B2500, kGroups = 16;

        std::string gameText(uint32_t id)
        {
            const uint32_t group = id >> 24, number = id & 0xFFFFFFu;
            const uint32_t texts = group < kGroups ? u32(kTextGroups + group * 4) : 0, count = guest::isPointer(texts) ? u32(texts + 4) : 0;
            if (number == 0 || number > count || count > 0x4000)
                return {};
            return guest::text(texts + 8 + count * 4 + u32(texts + 4 + number * 4), 64);
        }

        List window()
        {
            List out;
            const uint32_t top = u32(kWindows + 4), open = u32(kWindows + 0xE8);
            if (open == 0 || open > 32 || !guest::isPointer(top))
                return out;
            const uint32_t made = u32(top + 0xDC), rows = guest::isPointer(made) ? u32(made + 0x70) : 0, count = guest::isPointer(made) ? u32(made + 0x74) : 0;
            const uint32_t selected = u32(top + 0x58);
            if (!guest::isPointer(rows) || count == 0 || count > kMaxRows || selected >= count)
                return out;
            for (uint32_t i = 0; i < count; ++i)
            {
                // A setting of Options (kind 0xC) has its name in what its second word points to.
                const uint32_t row = rows + i * kRowSize, setting = u32(row) == 0xC ? u32(row + 4) : 0;
                out.rows.push_back(gameText(guest::isPointer(setting) ? u32(setting + 0x50) : u32(row + 8)));
            }
            out.selected = static_cast<int>(selected);
            out.kind = List::Window;
            return out;
        }

        // The Unit Menu, UNIT TYPE, EQUIP's two lists, and a question's Yes and No.
        List box(uint32_t t)
        {
            constexpr uint32_t kShown = 12; // the rows' words from +0xF8, the row selected at +0x130
            List out;
            out.kind = List::Box;
            const uint32_t selected = u32(t + 0x130);
            for (uint32_t i = 0; i < kShown && guest::isPointer(u32(t + 0xF8 + i * 4)); ++i)
                out.rows.push_back(guest::text(u32(t + 0xF8 + i * 4), 64));
            out.selected = selected < out.rows.size() ? static_cast<int>(selected) : -1;
            return out;
        }

        // The briefing's units: which of those shown is selected at +0x50, how many are scrolled off above them at +0x54, how many are shown at
        // +0x5C, their rows' tasks from +0x78, and at +0x6C the pad it listens to: 0 under a menu, the starting places or a question, where the
        // list is still there. A row's task has its place at +0x50 and 1 at +0x70 when it is the one selected.
        List units(uint32_t t)
        {
            List out;
            out.kind = List::Units;
            const uint32_t selected = u32(t + 0x50), count = u32(t + 0x5C), row = selected < count && count <= 12 ? u32(t + 0x78 + selected * 4) : 0;
            if (u32(t + 0x6C) == 0 || !guest::isPointer(row) || u32(row + 0x70) != 1)
                return out;
            out.rows.assign(count, {});
            out.selected = static_cast<int>(selected);
            out.x = guest::f32(row + 0x50), out.y = guest::f32(row + 0x54);
            return out;
        }

        // A menu's task: 1 at +0x50 while it has the cursor, its rows' tasks from +0x5C, how many at +0xA4, the row selected at +0xA5 (bytes).
        // A row's words are at +0x5C, its place at +0x64. Each menu is of a kind of its own, so it is told by that.
        List menu(uint32_t t)
        {
            constexpr uint32_t kRows = 0x5C, kCount = 0xA4, kSelected = 0xA5, kWords = 0x5C;
            List out;
            const uint32_t count = guest::u8(t + kCount), selected = guest::u8(t + kSelected);
            if (guest::u8(t + 0x50) != 1 || count < 2 || count > (kCount - kRows) / 4 || selected >= count)
                return out;
            for (uint32_t i = 0; i < count; ++i)
            {
                const uint32_t row = u32(t + kRows + i * 4), words = guest::isPointer(row) && row % 4 == 0 ? u32(row + kWords) : 0;
                if (!guest::isPointer(words))
                    return {};
                out.rows.push_back(guest::text(words, 64));
            }
            out.selected = static_cast<int>(selected);
            const uint32_t at = u32(t + kRows + selected * 4) + 0x64;
            out.x = guest::f32(at), out.y = guest::f32(at + 4);
            return out;
        }
    }

    std::vector<List> read(uint32_t scene)
    {
        constexpr uint32_t kList = 0x585A48, kUnitMenu = 0x5856B8, kQuestion = 0x5864F8, kUnits = 0x583020;
        std::vector<List> all;
        if (!guest::usaDisc())
            return all;
        const auto add = [&](List l) {
            if (l.selected >= 0 && (l.kind == List::Units || !l.rows[static_cast<size_t>(l.selected)].empty()))
                all.push_back(std::move(l));
        };
        add(window());
        if (scene == chronicles::kMenuScene) // Chronicles' own menu: no task holds its row
        {
            const uint32_t selected = u32(0x5389D0);
            if (selected < 2)
                add({{"New Game", "Load"}, static_cast<int>(selected), List::Menu, 320.0f, 291.0f + 30.0f * static_cast<float>(selected)});
        }
        uint32_t t = u32(guest::kRootTask);
        for (int n = 0; n < guest::kMaxTasks && guest::isPointer(t); ++n, t = u32(t))
        {
            const uint32_t kind = u32(t + 0x4C);
            add(kind == kList || kind == kUnitMenu || kind == kQuestion ? box(t) : kind == kUnits ? units(t) : menu(t));
        }
        return all;
    }
}
