#include "movelist.h"

#include "guest.h"

#include <cctype>

namespace sc3a::movelist
{
    using guest::isPointer;
    using guest::u16;
    using guest::u32;

    namespace
    {
        // The Command List's state (USA, SLUS-21216; found by comparing RAM dumps, see docs/GAME.md):
        //   0x5260E4  the move strings: +4 their count, +8 an offset per string, then the strings (from the offsets'
        //             end). Each move is five strings: command, name, attack levels, two empty.
        //   0x526188  the scroll of each of the 8 tabs (a word each)
        //   0x5261A8  the selected row on the screen (0..3)
        //   0x5261AC  the tab (0 A, 1 B, 2 K, 3 Sim, 4 Run, 5 T, 6 SP, 7 Sign; 8 HELP)
        //   0x5261C8  each tab's list: a word count, then 6 bytes a move (two halfwords, then the move's name's string
        //             number: its command is the string before, its levels the one after)
        constexpr uint32_t kStrings = 0x5260E4, kScroll = 0x526188, kRow = 0x5261A8, kTab = 0x5261AC, kLists = 0x5261C8;
        constexpr uint32_t kTabs = 8;
        const char *const kTabNames[kTabs] = {"A", "B", "K", "Sim, simultaneous", "Run", "T, throws", "SP", "Sign"};

        // String n of the move strings, or false when the block doesn't look like one.
        bool moveString(uint32_t n, std::string &out)
        {
            const uint32_t block = u32(kStrings);
            if (!isPointer(block))
                return false;
            const uint32_t count = u32(block + 4);
            if (count == 0 || count > 8000 || n >= count)
                return false;
            const uint32_t offsets = block + 8, strings = offsets + 4 * count, at = u32(offsets + 4 * n);
            if (at > 0x80000u)
                return false;
            out = guest::text(strings + at);
            return true;
        }

        std::string g_lastKey; // the tab and move last said
        std::string g_pending; // seen once: said when seen twice running (the list's state settles a frame later)
        bool g_named = false;  // the tab was named since the list opened

        std::string direction(int n)
        {
            static const char *const names[] = {"down back", "down", "down forward", "back", "neutral",
                                                "forward", "up back", "up", "up forward"};
            return n >= 1 && n <= 9 ? names[n - 1] : "direction";
        }

    }

    // The move list's icons: 24-32 arrows (numpad 1-9), 33-36 A B K G, 37-45 hollow arrows (hold the direction),
    // 46-49 dark buttons (hold the button).
    std::string iconWords(int n)
    {
        static const char *const buttons[] = {"A", "B", "K", "G"};
        if (n >= 24 && n <= 32)
            return direction(n - 23);
        if (n >= 33 && n <= 36)
            return buttons[n - 33];
        if (n >= 37 && n <= 45)
            return "hold " + direction(n - 36);
        if (n >= 46 && n <= 49)
            return std::string("hold ") + buttons[n - 46];
        return "button";
    }

    std::string spokenCommand(const std::string &raw)
    {
        std::string out;
        // A word: a space before it unless the text ends with one or with "+" (A+B stays together).
        auto word = [&](const std::string &w) {
            if (!out.empty() && out.back() != ' ' && out.back() != '+')
                out += ' ';
            out += w;
        };
        std::string text; // literal text being gathered ("While Crouching", "or")
        // Literal text: words such as "While Crouching" (a comma after them when an input follows a space, "While
        // Crouching, A"), "or", "(except" ... ")" (the parenthesis kept against what it closes).
        auto flush = [&] {
            size_t b = text.find_first_not_of(' '), e = text.find_last_not_of(' ');
            if (b != std::string::npos)
            {
                const std::string w = text.substr(b, e - b + 1);
                if (w[0] == ')')
                    out += w;
                else
                    word(w);
                const size_t opens = w.rfind('('), closes = w.rfind(')');
                const bool open = opens != std::string::npos && (closes == std::string::npos || opens > closes);
                if (e + 1 < text.size() && w != "or" && !open)
                    out += ',';
            }
            text.clear();
        };
        for (size_t i = 0; i < raw.size(); ++i)
        {
            const char c = raw[i] == '\n' ? ' ' : raw[i]; // a command of two lines
            if (raw.compare(i, 2, "$Q") == 0 && i + 2 < raw.size() && std::isdigit(static_cast<unsigned char>(raw[i + 2])))
            {
                flush();
                size_t j = i + 2;
                int n = 0;
                while (j < raw.size() && std::isdigit(static_cast<unsigned char>(raw[j])))
                    n = n * 10 + (raw[j++] - '0');
                if (j < raw.size() && raw[j] == '/')
                    ++j;
                word(iconWords(n));
                i = j - 1;
            }
            else if (raw.compare(i, 2, "<s") == 0) // a slide: the inputs inside, then the one after, in one motion
            {
                flush();
                word("slide");
                ++i;
            }
            else if (raw.compare(i, 2, "s>") == 0)
                ++i;
            else if (c == '+')
            {
                flush();
                out += '+';
            }
            else if (c == ' ' && text.find_first_not_of(' ') == std::string::npos)
            {
                // between inputs: a pause in the command ("A, A")
                text.clear();
                if (!out.empty() && out.back() != ',' && out.back() != '+')
                    out += ',';
            }
            else if (c == '\x19') // the Legend's "Neutral": the directional button let go
            {
                flush();
                word("neutral");
            }
            else if (c == '_')
            {
                flush();
                word("or");
            }
            else if (c == '~')
            {
                flush();
                if (!out.empty() && out.back() != ',')
                    out += ',';
                word("then");
            }
            else if (c == '[')
            {
                flush();
                word("hold");
            }
            else if (c == ']')
                flush();
            else
                text += c;
        }
        flush();
        // Tidy: "While Crouching, A" keeps its comma; no comma at the end or before another comma.
        std::string tidy;
        for (size_t i = 0; i < out.size(); ++i)
        {
            if (out[i] == ',' && (i + 1 == out.size() || out[i + 1] == ','))
                continue;
            if (out[i] == ',' && i + 1 < out.size() && out[i + 1] != ' ')
            {
                tidy += ", ";
                continue;
            }
            tidy += out[i];
        }
        while (!tidy.empty() && (tidy.back() == ' ' || tidy.back() == ','))
            tidy.pop_back();
        return tidy;
    }

    std::string spokenLevels(const std::string &raw)
    {
        // Each byte one hit's level, as the list draws it: the signs of the HELP page's Legend, in its order. The lists of all 25 characters have
        // no other. (Any other: no levels said rather than wrong ones.)
        std::string out;
        for (unsigned char b : raw)
        {
            const char *w = b == 0x01 ? "high" : b == 0x11 ? "mid" : b == 0x19 ? "special mid" : b == 0x21 ? "special low" : b == 0x29 ? "low" : b == 0x34 ? "throw" : nullptr;
            if (w == nullptr)
                return {};
            out += (out.empty() ? "" : ", ") + std::string(w);
        }
        return out;
    }

    std::string spokenProperties(const std::string &raw)
    {
        // The rest of the Legend's signs, which stand below the levels, a line each.
        std::string out;
        for (char b : raw)
        {
            const char *w = b == '9' ? "unblockable" : b == 'A' ? "attack throw" : b == 'I' ? "special movement" : b == 'Q' ? "guard break" : b == 'Y' ? "guard impact"
                            : b == 'a' ? "switch to stance" : nullptr;
            if (w != nullptr)
                out += (out.empty() ? "" : ", ") + std::string(w);
        }
        return out;
    }

    std::string spokenMove(const std::string &name, const std::string &command, const std::string &levels, const std::string &properties)
    {
        std::string out = name; // empty for every move of the bonus characters: the game gives them none
        auto sentence = [&](const std::string &w) {
            if (!w.empty())
                out += (out.empty() ? "" : ". ") + w;
        };
        const std::string l = spokenLevels(levels), p = spokenProperties(properties);
        sentence(spokenCommand(command));
        sentence(l + (l.empty() || p.empty() ? "" : ", ") + p);
        return out + ".";
    }

    void reset()
    {
        g_lastKey.clear();
        g_pending.clear();
        g_named = false;
    }

    bool frame(std::string &say)
    {
        say.clear();
        if (!guest::usaDisc())
            return false;
        const uint32_t tab = u32(kTab), row = u32(kRow);
        if (tab >= kTabs) // HELP (or not a list state): the generic reader reads the page
        {
            reset();
            return false;
        }
        const uint32_t list = u32(kLists + 4 * tab);
        if (!isPointer(list))
            return false;
        const uint32_t count = u32(list);
        if (count > 500 || row > 16)
            return false;
        std::string key = std::to_string(tab) + ":";
        std::string words;
        if (count == 0)
        {
            key += "empty";
            words = "no moves";
        }
        else
        {
            const uint32_t index = u32(kScroll + 4 * tab) + row;
            if (index >= count)
                return true; // between states: wait
            const uint32_t n = u16(list + 4 + 6 * index + 4);
            std::string command, name, levels, properties;
            if (n == 0 || !moveString(n - 1, command) || !moveString(n, name) || !moveString(n + 1, levels))
                return false;
            key += std::to_string(index);
            moveString(n + 2, properties); // none: nothing said of them
            words = spokenMove(name, command, levels, properties);
        }
        if (key == g_lastKey)
            return true;
        if (key != g_pending)
        {
            g_pending = key;
            return true;
        }
        const bool newTab = !g_named || g_lastKey.substr(0, g_lastKey.find(':')) != key.substr(0, key.find(':'));
        say = newTab ? std::string(kTabNames[tab]) + " tab. " + words : words;
        g_lastKey = key;
        g_named = true;
        return true;
    }
}
