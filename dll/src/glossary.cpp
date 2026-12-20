#include "glossary.h"
#include "guest.h"
#include "movelist.h"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace sc3a::glossary
{
    using guest::u16;
    using guest::u32;

    namespace
    {
        constexpr uint32_t kPageTask = 0x584260; // +0xC4: the page's text
        constexpr uint32_t kTextTask = 0x581D10; // +0x60: the text it draws, +0x64: the first row shown
        constexpr int kRowsShown = 7;

        struct Page
        {
            uint32_t text = 0; // 0: no page is up
            int first = 0;
        };

        Page find()
        {
            Page p;
            uint32_t pageText = 0;
            int n = 0;
            for (uint32_t t = u32(guest::kRootTask); guest::isPointer(t) && n < guest::kMaxTasks; t = u32(t), ++n)
                if (u32(t + 0x4C) == kPageTask)
                    pageText = u32(t + 0xC4);
            if (!guest::isPointer(pageText))
                return p;
            n = 0;
            for (uint32_t t = u32(guest::kRootTask); guest::isPointer(t) && n < guest::kMaxTasks; t = u32(t), ++n)
                if (u32(t + 0x4C) == kTextTask && u32(t + 0x60) == pageText)
                    p.text = pageText, p.first = u16(t + 0x64);
            return p;
        }

        bool g_again = true; // the page is news
    }

    std::vector<std::string> rows(const std::string &raw)
    {
        std::vector<std::string> out(1);
        bool icon = false; // the last thing written was a button: a word after it needs a space, "'s" or "+" doesn't
        bool slide = false;
        const auto number = [&](size_t &at) {
            int n = 0;
            while (at < raw.size() && std::isdigit(static_cast<unsigned char>(raw[at])))
                n = n * 10 + (raw[at++] - '0');
            return n;
        };
        const auto space = [&] {
            std::string &row = out.back();
            if (!row.empty() && std::strchr(" +(\"", row.back()) == nullptr)
                row += ' ';
        };
        const auto trim = [&] {
            while (!out.back().empty() && out.back().back() == ' ')
                out.back().pop_back();
        };
        for (size_t i = 0; i < raw.size();)
        {
            const char c = raw[i];
            if (c == '$' && i + 1 < raw.size())
            {
                const char code = raw[i + 1];
                i += 2;
                if (code == 'Q') // a button's picture
                {
                    const int n = number(i);
                    space();
                    if (slide)
                        out.back() += "slide ";
                    slide = false;
                    out.back() += movelist::iconWords(n);
                    icon = true;
                }
                else if (code == 'z') // the size, "$z0.75/0.75": a small button is one slid over
                {
                    const size_t from = i;
                    while (i < raw.size() && (std::isdigit(static_cast<unsigned char>(raw[i])) || raw[i] == '.'))
                        ++i;
                    slide = raw.compare(from, i - from, "1.0") != 0;
                    if (i < raw.size() && raw[i] == '/')
                        ++i;
                    while (i < raw.size() && (std::isdigit(static_cast<unsigned char>(raw[i])) || raw[i] == '.'))
                        ++i;
                }
                else // a colour ($I6, $I0), a little up or down ($U3, $D3)
                    number(i);
                if (i < raw.size() && raw[i] == '/')
                    ++i;
                continue;
            }
            ++i;
            if (c == '\n')
            {
                trim();
                out.emplace_back();
                icon = false;
                continue;
            }
            if (c == '<' && raw.compare(i, 5, "WHTE>") == 0) // a slip of the game's own, in "Jump"
            {
                i += 5;
                continue;
            }
            if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) > 0x7E)
                continue;
            if (icon && std::isalnum(static_cast<unsigned char>(c)))
                space();
            icon = false;
            if (c == ',' || c == '.')
                trim(); // ("in $I6/midair$I0/ , it is")
            if (c != ' ' || (!out.back().empty() && out.back().back() != ' '))
                out.back() += c;
        }
        trim();
        while (!out.empty() && out.back().empty())
            out.pop_back();
        return out;
    }

    std::string whole(const std::string &term, const std::vector<std::string> &rows)
    {
        std::string out = term;
        bool heading = false;
        const auto stop = [&] {
            if (!out.empty() && std::strchr(".!?:,", out.back()) == nullptr)
                out += '.';
        };
        stop();
        for (const std::string &row : rows)
        {
            if (row.empty()) // the end of a part
            {
                if (!heading)
                    stop();
                continue;
            }
            if (!out.empty())
                out += ' ';
            heading = row.size() > 2 && row.front() == '[' && row.back() == ']';
            out += heading ? row.substr(1, row.size() - 2) + ":" : row;
        }
        if (!heading)
            stop();
        return out;
    }

    void arrive() { g_again = true; }

    bool frame(uint32_t scene, const std::string &term, std::vector<Say> &say)
    {
        static std::string seen, said; // the term and its text, last frame and when last read
        static int steady = 0, first = 0;
        const Page page = scene == kScene && guest::usaDisc() ? find() : Page{};
        if (page.text == 0)
        {
            g_again = true;
            seen.clear();
            return false;
        }
        const std::string raw = guest::text(page.text, 8192);
        const std::string now = term + "\n" + raw;
        steady = now == seen ? steady + 1 : 1;
        seen = now;
        if (steady < 2 || (term.empty() && steady < 30)) // its name is drawn a little after the page opens
            return true;
        const std::vector<std::string> lines = rows(raw);
        if (g_again || now != said)
        {
            say.push_back({whole(term, lines), true});
            g_again = false;
            said = now;
        }
        else if (page.first != first) // scrolled: the row that came into view
        {
            const size_t row = static_cast<size_t>(page.first > first ? page.first + kRowsShown - 1 : page.first);
            std::string line = row < lines.size() ? lines[row] : std::string();
            if (line.size() > 2 && line.front() == '[' && line.back() == ']')
                line = line.substr(1, line.size() - 2);
            say.push_back({line.empty() ? "blank" : line, true});
        }
        first = page.first;
        return true;
    }
}
