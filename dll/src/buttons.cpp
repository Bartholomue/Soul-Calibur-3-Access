#include "buttons.h"

#include <algorithm>
#include <cctype>
#include <iterator>

namespace sc3a::buttons
{
    namespace
    {
        constexpr uint32_t kGone = 120;   // frames without it: it may be told again when it comes back
        constexpr uint32_t kQuiet = 15;   // after the last words and the last press
        constexpr uint32_t kAgain = 60;   // after the last press, when a press cut them off: not begun again at each weapon looked through
        constexpr uint32_t kAlone = 60;   // a page whose own words don't come isn't waited for longer
        constexpr int kFrames = 3;        // drawn that often, to count

        bool isPad(int icon) { return (icon >= 0 && icon < 24) || icon == 51 || icon == 53 || icon == 55; } // not a move's: A, B, K, G and the directions

        // Without the codes of the text renderer ("#X", "$c0"), its pictures of arrows and the line's ends, trimmed.
        std::string plain(const std::string &part)
        {
            std::string out;
            for (size_t i = 0; i < part.size(); ++i)
            {
                const char c = part[i];
                if ((c == '#' || c == '$') && i + 1 < part.size() && std::isalpha(static_cast<unsigned char>(part[i + 1])))
                {
                    ++i;
                    while (c == '$' && i + 1 < part.size() && (std::isdigit(static_cast<unsigned char>(part[i + 1])) || part[i + 1] == '.' || part[i + 1] == '/'))
                        ++i; // ("$A0.987/")
                }
                else if (static_cast<unsigned char>(c) >= 0x20 && (c & 0xC0) != 0x80 && !(c == ' ' && (out.empty() || out.back() == ' ')))
                    out += c;
            }
            while (!out.empty() && out.back() == ' ')
                out.pop_back();
            return out;
        }
    }

    Line split(const std::string &line)
    {
        Line out;
        std::string part;
        for (size_t i = 0; i < line.size(); ++i)
        {
            if (line.compare(i, 2, "$Q") == 0 && i + 2 < line.size() && std::isdigit(static_cast<unsigned char>(line[i + 2])))
            {
                size_t j = i + 2;
                int n = 0;
                while (j < line.size() && n < 1000 && std::isdigit(static_cast<unsigned char>(line[j])))
                    n = n * 10 + (line[j++] - '0');
                if (j < line.size() && line[j] == '/')
                    ++j;
                out.parts.push_back(part);
                out.icons.push_back(n);
                part.clear();
                i = j - 1;
            }
            else
                part += line[i];
        }
        out.parts.push_back(part);
        return out;
    }

    Help read(const Line &line, std::string (*nameOf)(int icon))
    {
        if (line.icons.empty() || line.parts.size() != line.icons.size() + 1 || !plain(line.parts[0]).empty() ||
            !std::all_of(line.icons.begin(), line.icons.end(), isPad))
            return {};
        Help out;
        std::string names;
        bool together = false; // "$Q9/+$Q7/+$Q12/ Move Model": held together
        for (size_t k = 0; k < line.icons.size(); ++k)
        {
            names += (names.empty() ? "" : together ? " + " : " or ") + nameOf(line.icons[k]);
            std::string words = plain(line.parts[k + 1]);
            if (words.compare(0, 1, ":") == 0) // ("Triangle or Square : Cancel")
                words = plain(words.substr(1));
            together = words == "+" && k + 1 < line.icons.size();
            if (words.empty() || together)
                continue;
            if (std::islower(static_cast<unsigned char>(words[0])) || words.find('%') != std::string::npos || std::ispunct(static_cast<unsigned char>(words[0])))
                return {};
            // "Change Tabs START BUTTON: Go to Menu": the next one, written out.
            std::string next;
            for (const char *button : {" SELECT BUTTON: ", " START BUTTON: "})
                if (const size_t at = words.find(button); at != std::string::npos)
                    next = written(words.substr(at + 1)), words.erase(at);
            names[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(names[0]))); // ("right stick")
            out.phrases.push_back(names + ": " + words);
            if (!next.empty())
                out.phrases.push_back(next);
            names.clear();
        }
        out.help = true;
        return out;
    }

    std::string written(const std::string &text)
    {
        for (const char *name : {"SELECT", "START"})
        {
            const std::string begins = std::string(name) + " BUTTON: ";
            if (text.size() > begins.size() && text.compare(0, begins.size(), begins) == 0)
                return std::string(name) + ": " + text.substr(begins.size());
        }
        return {};
    }

    bool universal(const std::string &phrase)
    {
        for (const char *p : {"D-pad: Mode Select", "Up or Down: Select", "Left or Right: Select preference", "Left or Right: Change setting"})
            if (phrase == p)
                return true;
        const size_t at = phrase.find(": ");
        if (at == std::string::npos)
            return false;
        for (size_t from = 0; from < at;) // ("Cross or Circle")
        {
            const size_t next = std::min(phrase.find(" or ", from), at);
            const std::string name = phrase.substr(from, next - from);
            if (name != "Cross" && name != "Circle" && name != "Triangle" && name != "Square")
                return false;
            from = next + 4;
        }
        const std::string words = phrase.substr(at + 2);
        for (const char *w : {"Confirm", "OK", "Next", "Start Battle", "Match Start", "Back", "Cancel", "Exit", "Close details"})
            if (words == w)
                return true;
        return false;
    }

    std::string Teller::frame(const std::vector<std::string> &phrases, const Now &now)
    {
        if (now.page != m_page)
            forget();
        m_page = now.page;
        for (const std::string &p : phrases)
        {
            Phrase &f = m_phrases[p];
            if (f.frames == 0)
                f.since = now.tick;
            f.last = now.tick;
            ++f.frames;
        }
        for (auto it = m_phrases.begin(); it != m_phrases.end();)
            it = !now.keep && now.tick - it->second.last > kGone ? m_phrases.erase(it) : std::next(it);
        if (!now.idle || now.tick - now.pressed < (m_cut ? kAgain : kQuiet) || now.tick - now.spoke < kQuiet)
            return {};
        const bool first = std::none_of(m_phrases.begin(), m_phrases.end(), [](const auto &p) { return p.second.told; });
        std::string out;
        std::vector<std::string> telling;
        for (const std::string &p : phrases) // (a blinking one: as it is there)
        {
            const Phrase &f = m_phrases[p];
            if (f.told || f.frames < kFrames)
                continue;
            if (first && (now.spoke == 0 || now.spoke + kAlone < f.since) && now.tick - f.since < kAlone)
                return {}; // the screen's own words are still to come
            out += (out.empty() ? "" : " ") + p + ".";
            telling.push_back(p);
        }
        if (out.empty())
            return {};
        for (const std::string &p : telling)
            m_phrases[p].told = true;
        m_told = telling;
        m_cut = false;
        return out;
    }

    void Teller::unheard()
    {
        for (const std::string &p : m_told)
            if (const auto at = m_phrases.find(p); at != m_phrases.end())
                at->second.told = false;
        m_told.clear();
        m_cut = true;
    }

    void Teller::forget() { m_phrases.clear(), m_told.clear(), m_cut = false; }
}
